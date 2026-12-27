// The projection screen, for Android Auto and CarPlay: shows the state of the connection, and hides
// itself while the phone's picture is on the layer below. The selected program does the rest, see
// hal/projection.h.
#include "ui/android_auto_screen.h"

#include "hal/androidauto_client.h"
#include "hal/bluetooth.h"
#include "hal/display.h"
#include "hal/knob.h"
#include "core/log_timing.h"
#include "core/navigation.h"
#include "core/async_worker.h"
#include "core/sized_thread.h"
#include "ui/bluetooth_screen.h"
#include "ui/staging/nav_rail.h"
#include "ui/staging/theme.h"
#include "ui/staging/fonts.h"
#include "ui/staging/icons.h"
#include "ui/staging/home_dashboard.h"

namespace ui {

namespace {

// Process-lifetime, intentionally never freed -- same convention as
// every other process-lifetime singleton in this codebase (e.g.
// bluetooth_screen.cpp's bt_handle()).
hal::AndroidAutoClient & client() {
    static hal::AndroidAutoClient c;
    return c;
}

struct ParsedStatus {
    std::string name;
    std::string detail;
};

// Parses androidauto_client.h's raw reply line ("STATE <name>
// <message...>", "OK", or "ERR <reason>") into a (name, detail) pair
// for display. Deliberately just string splitting -- the client
// intentionally has no shared enum with the sidecar (see
// androidauto_client.h's header comment on why), so this is the UI's
// own best-effort parse of the sidecar's text protocol, not a strict
// contract either side depends on.
ParsedStatus parse_status_line(const std::string & line) {
    if (line.rfind("STATE ", 0) == 0) {
        std::string rest = line.substr(6);
        auto sp = rest.find(' ');
        if (sp == std::string::npos) return {rest, ""};
        return {rest.substr(0, sp), rest.substr(sp + 1)};
    }
    if (line.rfind("ERR ", 0) == 0) {
        return {"Unreachable", line.substr(4)};
    }
    return {"Unknown", line};
}

lv_color_t color_for_state_name(const std::string & name) {
    if (name == "Connected") return staging_ui::theme::success();
    if (name == "Failed" || name == "Unreachable") return staging_ui::theme::danger();
    if (name == "Idle") return staging_ui::theme::text_secondary();
    return staging_ui::theme::accent_primary();
}

// 2026-09-05: consolidated onto the shared status poller -- see
// androidauto_client.h's own AndroidAutoStatusSnapshot comment. This
// screen used to run its OWN background poll thread/socket (a real
// hardware freeze fix at the time, see git history for the original
// PollCache/poll_background_loop() this replaced), duplicating exactly
// what status_bar.cpp and home_dashboard.cpp were each also doing
// independently -- 3 sockets/threads for the same STATUS polling. Now
// reads hal::cached_android_auto_status(), which never blocks (the
// real socket I/O happens on the one shared background thread), so no
// per-screen cache/thread is needed here anymore either. This screen
// is the one caller that needs allow_spawn=true (opening it IS "AA
// mode active", the documented spawn trigger) -- toggled via
// hal::set_android_auto_status_poll_allow_spawn() below, on create and
// on delete.

struct Widgets {
    // The whole instructions/status card -- see poll_timer_cb()'s
    // comment on why this gets hidden entirely (not just its
    // contents) once connected.
    lv_obj_t * content;
    lv_obj_t * state_label;
    lv_obj_t * detail_label;
    lv_obj_t * title;
    lv_obj_t * subtitle;
    lv_obj_t * cta_btn;
    lv_obj_t * cta_label;
    // Tracks whether hal::hide_display() has already been called, so
    // poll_timer_cb() only issues the ioctl on an actual Connected/
    // not-Connected transition rather than every 500ms tick.
    bool display_hidden = false;
    bool was_connected = false;
    // Tracks which copy/callback the CTA button currently shows, same
    // once-per-transition reasoning as display_hidden above -- see
    // poll_timer_cb()'s own comment.
    bool showing_resume = false;

    // 2026-11-13: not-yet-connected copy is now rendered from one computed
    // IdleMode (render_idle_mode()) instead of piecemeal per-transition
    // label updates -- those left "Connecting..." on screen forever after
    // a Connect tap that didn't produce a session (nothing ever reset it
    // unless has_pending_aa_connection() happened to flip).
    int shown_idle_mode = -1;
    uint32_t connect_tapped_ms = 0;  // lv_tick of the last Connect tap, 0 = none in flight
    bool connect_failed = false;     // last tap timed out without a session
    uint32_t resume_tapped_ms = 0;   // lv_tick of the last Resume tap, 0 = none
    int lost_ticks = 0;              // consecutive "Unreachable" polls while connected
};

enum class IdleMode { Waiting, PendingReady, Connecting, Failed, NotInstalled };

// How long a Connect tap shows "Connecting..." with no sign of a session
// before giving up and offering "Try again".
constexpr uint32_t kConnectTimeoutMs = 20000;
// How long "Resuming..." waits for the phone to grant projected focus.
constexpr uint32_t kResumeTimeoutMs = 5000;

void render_idle_mode(Widgets * w, IdleMode mode) {
    if (static_cast<int>(mode) == w->shown_idle_mode) return;
    w->shown_idle_mode = static_cast<int>(mode);
    const char * name = hal::selected_projection().name;
    switch (mode) {
        case IdleMode::NotInstalled:
            lv_label_set_text_fmt(w->title, "%s isn't included", name);
            lv_label_set_text(w->subtitle, "This version of the software can't do that yet. You can change Phone Projection in Settings.");
            lv_label_set_text(w->cta_label, "Connect (Wireless)");
            break;
        case IdleMode::Waiting:
            lv_label_set_text(w->title, "Ready to connect");
            lv_label_set_text(w->subtitle, "Waiting for your phone. Not paired yet? Pair it from the Bluetooth screen.");
            lv_label_set_text(w->cta_label, "Connect (Wireless)");
            break;
        case IdleMode::PendingReady:
            lv_label_set_text(w->title, "Phone connected");
            lv_label_set_text(w->subtitle, "Android Auto is ready -- tap Connect to start.");
            lv_label_set_text(w->cta_label, "Connect (Wireless)");
            break;
        case IdleMode::Connecting:
            lv_label_set_text(w->title, "Connecting to phone...");
            lv_label_set_text(w->subtitle, (std::string("Establishing wireless ") + name + " session...").c_str());
            lv_label_set_text(w->cta_label, "Connecting...");
            break;
        case IdleMode::Failed:
            lv_label_set_text(w->title, "Couldn't connect");
            lv_label_set_text(w->subtitle, (std::string("Check that Bluetooth, Wi-Fi and ") + name + " are on on the phone, then try again.").c_str());
            lv_label_set_text(w->cta_label, "Try again");
            break;
    }
    // Disabled while connecting: repeated taps used to spawn another
    // connect thread each time.
    if (mode == IdleMode::Connecting || mode == IdleMode::NotInstalled) {
        lv_obj_add_state(w->cta_btn, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(w->cta_btn, LV_STATE_DISABLED);
    }
}

// 2026-08-20: no longer sends "CONNECT" to the sidecar (a no-op there
// now -- see sidecars/androidauto/main.cpp's own protocol comment).
// Bluetooth connectivity is custom_ui's own job (hal::bluetooth.cpp's
// aa_profile_server_loop()) -- when "Auto-start phone projection"
// (AutoStartCarLink) is off, a connected phone's fd sits stashed there
// waiting for exactly this tap. hal::start_pending_aa_connection() is
// always safe to call: it's a no-op (returns false) if no phone has
// connected over the AA Bluetooth profile yet, same as the old
// requestConnect() was a no-op if the sidecar was unreachable.
// 2026-09-04: both start_pending_aa_connection() (a blocking
// sendmsg()/SCM_RIGHTS socket send) and auto_reconnect_paired_device()
// (dbus-send via connect_device()) can block for real time -- moved
// off the LVGL thread so tapping Connect doesn't freeze the UI. Fire-
// and-forget: the shared status poller (hal::cached_android_auto_status(),
// see this file's own header comment) picks up the resulting connection
// state on its own next cycle, same eventual-consistency model
// bt_load_worker already uses.
void connect_btn_cb(lv_event_t * e) {
    auto * w = static_cast<Widgets *>(lv_event_get_user_data(e));
    if (w) {
        w->connect_tapped_ms = lv_tick_get() | 1u;  // never 0 ("none in flight")
        w->connect_failed = false;
        render_idle_mode(w, IdleMode::Connecting);
    }
    core::SizedThread(core::kDefaultThreadStackSize, []() {
        if (!hal::start_pending_aa_connection()) {
            hal::BluetoothHandle & h = hal::shared_handle();
            hal::auto_reconnect_paired_device(h);
        }
    }).detach();
}

// 2026-08-19: real gap found on hardware -- once a session backgrounds
// itself (phone's own in-app exit/back control, see
// video_channel.cpp's onVideoFocusRequest() comment), this screen's
// content card comes back per poll_timer_cb()'s own showingVideo logic
// below, but it always showed the NOT-YET-CONNECTED copy ("Ready to
// connect" / "Connect (Wireless)") -- tapping Connect while already
// Connected is at best a confusing no-op (requestConnect() just
// restarts the whole handshake) and at worst disruptive. This sends
// "RESUME" instead, asking the phone to grant PROJECTED focus back --
// see AndroidAutoClient::requestResumeVideo()'s own comment.
void resume_btn_cb(lv_event_t * e) {
    // 2026-09-06: real UX report -- nothing changed on screen between
    // tapping this and poll_timer_cb() noticing the phone's own
    // response (up to a full poll interval away, see
    // hal::cached_android_auto_status()'s own comment). Cosmetic-only,
    // synchronous (this callback already runs on the LVGL thread) --
    // does not assert anything about the real native_focus state, just
    // acknowledges the tap.
    auto * w = static_cast<Widgets *>(lv_event_get_user_data(e));
    if (w && w->cta_label) {
        lv_label_set_text(w->cta_label, "Resuming...");
        w->resume_tapped_ms = lv_tick_get() | 1u;
    }
    // 2026-09-04: async, same reasoning as connect_btn_cb() above.
    core::SizedThread(core::kDefaultThreadStackSize, []() {
        client().requestResumeVideo();
        // 2026-09-06: see hal::notify_android_auto_resumed()'s own
        // comment -- wakes the shared poller to re-check real state
        // sooner than its own interval would, now that the sidecar has
        // actually processed this request (requestResumeVideo() is a
        // blocking round-trip -- see AndroidAutoClient::sendCommand()
        // -- so this fires only once that round-trip really finished).
        hal::notify_android_auto_resumed();
    }).detach();
}

// Polls the sidecar and refreshes the status widgets -- created
// against this screen, deleted alongside it (LV_EVENT_DELETE below) so
// it never fires against freed widgets after navigating away. The
// sidecar process itself (and whatever session it's driving) keeps
// running regardless of this screen's lifecycle.
void poll_timer_cb(lv_timer_t * timer) {
    auto * w = static_cast<Widgets *>(lv_timer_get_user_data(timer));

    hal::AndroidAutoStatusSnapshot snap = hal::cached_android_auto_status();
    ParsedStatus status = parse_status_line(snap.status_line);
    lv_label_set_text(w->state_label, status.name.c_str());
    lv_obj_set_style_text_color(w->state_label, color_for_state_name(status.name), 0);
    lv_label_set_text(w->detail_label, status.detail.c_str());

    bool connected = status.name == "Connected";

    // A single failed STATUS round-trip ("Unreachable" -- a socket error,
    // not a state the sidecar reported) used to end the session view
    // immediately and bounce the user to Home mid-drive. Require ~2s of
    // consecutive unreachable polls first; any real state the sidecar
    // reports (Idle etc.) still ends it straight away.
    if (connected) {
        w->lost_ticks = 0;
        w->connect_tapped_ms = 0;
        w->connect_failed = false;
    } else if (w->was_connected && status.name == "Unreachable" && ++w->lost_ticks < 4) {
        return;
    }

    if (connected) {
        w->was_connected = true;
    } else if (w->was_connected) {
        std::printf("%s ui: phone session ended/disconnected -- returning to LVGL menu\n",
                    core::log_timestamp().c_str());
        w->was_connected = false;
        if (w->display_hidden) {
            hal::show_display();
            w->display_hidden = false;
        }
        hal::androidauto_screen_active().store(false, std::memory_order_release);
        // 2026-09-05: real hardware bug found via code review -- when
        // AA is opened via the nav rail's own AA tab (nav_rail.cpp uses
        // core::navigation::replace(), not push()), the screen stack
        // depth stays at 1. ScreenManager::pop() explicitly refuses to
        // pop the root screen (stack_.size() <= 1), so this pop() was a
        // silent no-op in that case, stranding the user on the now-
        // disconnected AA screen with a blank card and no way back
        // except a manual nav-rail tap. Only actually returns to a
        // PREVIOUS screen via pop() when one genuinely exists on the
        // stack (i.e. AA was reached via push(), e.g. from the Home
        // Dashboard's own Quick Connect/bluetooth_screen.cpp's Connect
        // button) -- otherwise falls back to a fresh Home Dashboard via
        // replace(), matching what the nav-rail path expects to land on.
        if (core::navigation::depth() > 1) {
            core::navigation::pop();
        } else {
            core::navigation::replace(staging_ui::create_home_dashboard);
        }
        return;
    }

    bool nativeFocus = connected && snap.native_focus;
    bool showingVideo = connected && !nativeFocus;
    hal::androidauto_screen_active().store(showingVideo, std::memory_order_release);

    if (showingVideo) {
        lv_obj_add_flag(w->content, LV_OBJ_FLAG_HIDDEN);
        if (!w->display_hidden) {
            hal::hide_display();
            w->display_hidden = true;
        }
    } else {
        lv_obj_clear_flag(w->content, LV_OBJ_FLAG_HIDDEN);
        if (w->display_hidden) {
            hal::show_display();
            w->display_hidden = false;
        }
    }

    // Backgrounded (Connected but NATIVE focus) needs a "Resume" CTA,
    // not the not-yet-connected "Connect (Wireless)" one -- see
    // resume_btn_cb()'s own comment. Only touched on an actual
    // transition, same reasoning as display_hidden above.
    if (nativeFocus && !w->showing_resume) {
        lv_label_set_text(w->title, (std::string(hal::selected_projection().name) + " is running in the background").c_str());
        lv_label_set_text(w->subtitle, "The phone switched away from the projected view. Tap Resume to bring it back to the screen.");
        lv_label_set_text(w->cta_label, "Resume");
        lv_obj_remove_event_cb(w->cta_btn, connect_btn_cb);
        lv_obj_add_event_cb(w->cta_btn, resume_btn_cb, LV_EVENT_CLICKED, w);
        // 2026-11-13: real report -- Resume was greyed out. The button is
        // disabled while "Connecting..." (render_idle_mode()), and that
        // function isn't called again once connected, so a session that
        // connected and then dropped to the background kept the disabled
        // state. Resume must always be tappable.
        lv_obj_clear_state(w->cta_btn, LV_STATE_DISABLED);
        w->showing_resume = true;
    } else if (!nativeFocus && w->showing_resume) {
        lv_obj_remove_event_cb(w->cta_btn, resume_btn_cb);
        lv_obj_add_event_cb(w->cta_btn, connect_btn_cb, LV_EVENT_CLICKED, w);
        w->showing_resume = false;
        w->resume_tapped_ms = 0;
        w->shown_idle_mode = -1;  // force render_idle_mode() to redraw the not-connected copy
    }

    // "Resuming..." with no projected-focus grant after a few seconds:
    // put the button back so the user can retry instead of a stuck label.
    if (nativeFocus && w->resume_tapped_ms != 0 &&
        lv_tick_elaps(w->resume_tapped_ms) > kResumeTimeoutMs) {
        lv_label_set_text(w->cta_label, "Resume");
        w->resume_tapped_ms = 0;
    }

    // 2026-08-20: while sitting in the plain not-yet-connected state
    // (not nativeFocus/backgrounded, not showing the Resume CTA above),
    // distinguish "no phone connected yet" from "a phone connected over
    // Bluetooth and is waiting for you to tap Connect" -- this is the
    // whole point of the "Auto-start phone projection" setting being
    // off (see hal::has_pending_aa_connection()'s own header comment):
    // without this, the screen would look identical in both cases and
    // the user would have no idea a session is actually ready to start.
    // render_idle_mode() only touches labels when the mode changes. A
    // Connect tap shows Connecting for up to kConnectTimeoutMs, then
    // Failed ("Try again") if no session appeared.
    if (!connected) {
        bool pendingReady = hal::has_pending_aa_connection();
        IdleMode mode;
        if (!hal::projection_installed()) {
            mode = IdleMode::NotInstalled;
        } else if (status.name == "Connecting") {
            mode = IdleMode::Connecting;
        } else if (w->connect_tapped_ms != 0 && lv_tick_elaps(w->connect_tapped_ms) < kConnectTimeoutMs) {
            // Tapped recently; the sidecar may not report Connecting yet.
            mode = IdleMode::Connecting;
        } else {
            if (w->connect_tapped_ms != 0) {
                // Timed out without a session ever showing up.
                w->connect_tapped_ms = 0;
                w->connect_failed = true;
            }
            mode = pendingReady ? IdleMode::PendingReady
                 : w->connect_failed ? IdleMode::Failed
                 : IdleMode::Waiting;
        }
        render_idle_mode(w, mode);
    }
}

struct ScreenCtx {
    lv_timer_t * timer;
    Widgets * widgets;
};

// Number of Android Auto screens currently alive. Normally 0 or 1, but
// briefly 2 whenever a new AA screen is loaded while an old one is still
// animating out (replace()/pop() delete the outgoing screen only once
// the load animation finishes, i.e. AFTER the new one's factory ran).
// screen_delete_cb() only tears down the shared "AA mode" state when the
// LAST one goes away -- otherwise the outgoing copy's HIDE / allow_spawn
// =false / screen_active=false would clobber what the incoming copy just
// set up, leaving the projected video hidden behind a hidden GUI layer
// (a black screen) after e.g. a reverse-gear exit back to AA.
int g_live_aa_screens = 0;

// SHOW/HIDE must reach the sidecar in the order they were issued -- two
// independent detached threads (one from the incoming screen's create,
// one from the outgoing screen's delete) gave no such guarantee.
core::AsyncWorker & visibility_worker() {
    static core::AsyncWorker worker;
    return worker;
}

void screen_delete_cb(lv_event_t * e) {
    auto * ctx = static_cast<ScreenCtx *>(lv_event_get_user_data(e));
    lv_timer_delete(ctx->timer);
    // Unconditional even if another AA screen is still alive: that
    // screen's own Widgets::display_hidden starts out false, so it would
    // never call show_display() itself -- it re-hides on its next poll
    // tick if video is actually showing.
    if (ctx->widgets->display_hidden) {
        hal::show_display();
    }
    delete ctx->widgets;
    delete ctx;

    if (--g_live_aa_screens > 0) {
        return;
    }
    // 2026-09-04: async -- see connect_btn_cb()'s own comment. Nothing
    // downstream depends on this completing before navigation away
    // finishes; the sidecar just needs to eventually hear about it.
    visibility_worker().enqueue([]() { client().setVisible(false); });
    hal::androidauto_screen_active().store(false, std::memory_order_release);
    // This screen is the one caller that ever needs allow_spawn=true --
    // see this file's own header comment above poll_timer_cb(). Leaving
    // it on after navigating away would let a background status poll
    // spawn the sidecar even when this screen isn't the active one.
    hal::set_android_auto_status_poll_allow_spawn(false);
}

}  // namespace

lv_obj_t * create_android_auto_screen() {
    lv_obj_t * scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr, staging_ui::theme::bg(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_TRANSP, 0);

    // 1. Persistent 5-Icon Navigation Rail (Android Auto active)
    staging_ui::create_nav_rail(scr, staging_ui::NavDestination::AndroidAuto);

    ++g_live_aa_screens;
    // 2026-09-04: async -- see screen_delete_cb()'s own comment.
    visibility_worker().enqueue([]() { client().setVisible(true); });
    hal::androidauto_screen_active().store(false, std::memory_order_release);
    // See this file's own header comment above poll_timer_cb() -- this
    // screen being open IS "AA mode active", the documented spawn
    // trigger for the shared status poller.
    hal::set_android_auto_status_poll_allow_spawn(true);

    // 2. Main Content Card matching Home Dashboard geometry
    lv_obj_t * content = lv_obj_create(scr);
    staging_ui::theme::style_card(content);
    lv_obj_set_pos(content, staging_ui::theme::kRailWidth + 16, 8);
    lv_obj_set_size(content, 800 - (staging_ui::theme::kRailWidth + 32), 464);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(content, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(content, 32, 0);

    // Title & Instructions
    lv_obj_t * title = lv_label_create(content);
    lv_label_set_text(title, "Ready to connect");
    lv_obj_set_style_text_font(title, &lv_font_roboto_28, 0);
    lv_obj_set_style_text_color(title, staging_ui::theme::text_primary(), 0);

    lv_obj_t * subtitle = lv_label_create(content);
    lv_label_set_text(subtitle, "Waiting for your phone. Not paired yet? Pair it from the Bluetooth screen.");
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(subtitle, LV_PCT(100));
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_roboto_14, 0);
    lv_obj_set_style_text_color(subtitle, staging_ui::theme::text_secondary(), 0);

    // Connect (Wireless) CTA Button
    lv_obj_t * connect_btn = lv_button_create(content);
    lv_obj_remove_style_all(connect_btn);
    lv_obj_set_size(connect_btn, 360, 56);
    lv_obj_set_style_radius(connect_btn, staging_ui::theme::kPillRadius, 0);
    lv_obj_set_style_bg_color(connect_btn, staging_ui::theme::accent_primary(), 0);
    lv_obj_set_style_bg_opa(connect_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(connect_btn, lv_color_hex(0x6b9be8), LV_STATE_PRESSED);
    lv_obj_set_style_opa(connect_btn, LV_OPA_50, LV_STATE_DISABLED);  // while connecting
    staging_ui::theme::style_focusable(connect_btn);

    lv_obj_t * connect_label = lv_label_create(connect_btn);
    lv_label_set_text(connect_label, "Connect (Wireless)");
    lv_obj_set_style_text_font(connect_label, &lv_font_roboto_20, 0);
    lv_obj_set_style_text_color(connect_label, staging_ui::theme::text_on_accent(), 0);
    lv_obj_center(connect_label);

    if (core::navigation::focus_group()) {
        lv_group_add_obj(core::navigation::focus_group(), connect_btn);
        // 2026-09-06: needed now that this screen's group actually
        // holds the nav-rail buttons too (see nav_rail.h's own
        // attach_nav_rail_to_group() comment) -- create_nav_rail()
        // above already added those 5 first, so without this,
        // LVGL's own "auto-focus the first object added to an empty
        // group" behavior would leave one of THEM focused instead of
        // this screen's own action button, which is what a user
        // opening this screen actually wants selected first (instant
        // rotary click = Connect/Resume; turning it moves to the rail
        // from there).
        lv_group_focus_obj(connect_btn);
    }

    // Status Row
    lv_obj_t * status_row = lv_obj_create(content);
    lv_obj_remove_style_all(status_row);
    lv_obj_set_size(status_row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(status_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(status_row, 8, 0);

    // 2026-09-04: no longer a blocking client().statusLine() call here
    // -- see this file's own header comment above poll_timer_cb(). Shows
    // a neutral "Idle" placeholder for at most one 500ms tick (or until
    // the shared poller's own first result lands, whichever is later);
    // poll_timer_cb() corrects it immediately once a real value is
    // available, same as it already does for every subsequent change.
    lv_obj_t * state_body = lv_label_create(status_row);
    lv_label_set_text(state_body, "Idle");
    lv_obj_set_style_text_font(state_body, &lv_font_roboto_14, 0);
    lv_obj_set_style_text_color(state_body, color_for_state_name("Idle"), 0);

    lv_obj_t * detail_body = lv_label_create(status_row);
    lv_label_set_text(detail_body, "");
    lv_obj_set_style_text_font(detail_body, &lv_font_roboto_14, 0);
    lv_obj_set_style_text_color(detail_body, staging_ui::theme::text_secondary(), 0);

    auto * widgets = new Widgets{content, state_body, detail_body, title, subtitle, connect_btn, connect_label};
    lv_obj_add_event_cb(connect_btn, connect_btn_cb, LV_EVENT_CLICKED, widgets);

    lv_timer_t * timer = lv_timer_create(poll_timer_cb, 500, widgets);
    auto * ctx = new ScreenCtx{timer, widgets};
    lv_obj_add_event_cb(scr, screen_delete_cb, LV_EVENT_DELETE, ctx);

    return scr;
}

}  // namespace ui
