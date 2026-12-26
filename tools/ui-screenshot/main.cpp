// Draws the interface's System Information page into a picture, without a box.
//
// It's the real page: this links custom_ui's own compiled code, except its main(). Only what the
// page reads from the box is replaced, below, with values noted from the test car. It must not
// touch the computer it runs on, so system() and popen() do nothing.
//
// Usage: ui-screenshot VERSION OUTPUT.ppm

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sys/utsname.h>

#include "core/navigation.h"
#include "core/screen_manager.h"
#include "ui/staging/nav_rail.h"
#include "ui/staging/settings_screen.h"
#include "ui/staging/theme.h"

namespace {
constexpr int kWidth = 800, kHeight = 480;
std::string g_version;
uint32_t g_now = 0;
unsigned g_stat_reads = 0;
uint8_t g_pixels[kWidth * kHeight * 4];

FILE * text_file(const std::string & text) {
    FILE * f = std::tmpfile();
    if (!f) return nullptr;
    std::fwrite(text.data(), 1, text.size(), f);
    std::rewind(f);
    return f;
}

void run(uint32_t ms) {
    for (uint32_t end = g_now + ms; g_now < end; g_now += 5) lv_timer_handler();
}

// The button in the same row as `text`.
lv_obj_t * button_beside(lv_obj_t * obj, const char * text, lv_obj_t *& last_label) {
    if (lv_obj_check_type(obj, &lv_label_class) && std::strcmp(lv_label_get_text(obj), text) == 0) last_label = obj;
    if (last_label && lv_obj_check_type(obj, &lv_button_class)) return obj;
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        if (lv_obj_t * found = button_beside(lv_obj_get_child(obj, i), text, last_label)) return found;
    }
    return nullptr;
}
}  // namespace

// What the page reads from the box. The linker sends the interface's calls here (--wrap).
extern "C" {
FILE * __real_fopen(const char * path, const char * mode);
FILE * __wrap_fopen(const char * path, const char * mode) {
    if (std::strpbrk(mode, "wa+")) return nullptr;  // the page saves settings; not here
    if (!std::strcmp(path, "/proc/cpuinfo")) return text_file("model name\t: ARMv7 Processor rev 1 (v7l)\n");
    if (!std::strcmp(path, "/proc/meminfo")) return text_file("MemTotal: 169984 kB\nMemFree: 120000 kB\nMemAvailable: 136192 kB\n");
    if (!std::strcmp(path, "/proc/stat")) {  // 38.9% busy between readings
        const unsigned n = ++g_stat_reads;
        return text_file("cpu " + std::to_string(389 * n) + " 0 0 " + std::to_string(611 * n) + " 0 0 0 0\n");
    }
    if (!std::strcmp(path, "/proc/device-tree/compatible"))
        return text_file(std::string("arkmicro,ark1668-limcet\0arkmicro,ark1668\0", 42));
    if (!std::strncmp(path, "/sys/", 5) || !std::strncmp(path, "/proc/", 6)) return nullptr;
    return __real_fopen(path, mode);
}
int __wrap_open(const char *, int, ...) { return -1; }  // devices, and the equaliser's file
FILE * __wrap_popen(const char * command, const char *) {
    return text_file(std::strstr(command, "bluetoothd --version") ? BLUEZ_VERSION "\n" : "");
}
int __wrap_pclose(FILE * f) { return std::fclose(f); }
int __wrap_system(const char *) { return 0; }
int __wrap_uname(struct utsname * u) {
    std::strcpy(u->sysname, "Linux");
    std::strcpy(u->release, KERNEL_VERSION);
    std::strcpy(u->machine, "armv7l");
    return 0;
}
const char * __wrap__ZN4core13build_git_revEv() { return g_version.c_str(); }
int __wrap__ZN3hal21get_mcu_board_variantEv() { return 3; }
}
std::string mcu_version() __asm__("__wrap__ZN3hal15get_mcu_versionB5cxx11Ev");
std::string mcu_version() { return "Limcet-V1.0-1302"; }

int main(int argc, char ** argv) {
    if (argc != 3) { std::fprintf(stderr, "Usage: ui-screenshot VERSION OUTPUT.ppm\n"); return 1; }
    g_version = argv[1];
    lv_init();
    lv_tick_set_cb([] { return g_now; });
    lv_display_t * disp = lv_display_create(kWidth, kHeight);
    lv_display_set_buffers(disp, g_pixels, nullptr, sizeof(g_pixels), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, [](lv_display_t * d, const lv_area_t *, uint8_t *) { lv_display_flush_ready(d); });
    staging_ui::theme::init(disp);

    core::ScreenManager screens;
    core::navigation::init(screens);
    screens.set_group_rebind_hook(&staging_ui::attach_nav_rail_to_group);
    screens.push(staging_ui::create_settings_screen);
    run(500);
    lv_obj_t * label = nullptr;
    lv_obj_t * button = button_beside(screens.current(), "System Information", label);
    if (!button) { std::fprintf(stderr, "The System Information button wasn't found.\n"); return 1; }
    lv_obj_send_event(button, LV_EVENT_CLICKED, nullptr);
    run(2500);  // the processor reading needs a second

    FILE * out = __real_fopen(argv[2], "wb");
    if (!out) { std::perror(argv[2]); return 1; }
    std::fprintf(out, "P6\n%d %d\n255\n", kWidth, kHeight);
    for (int i = 0; i < kWidth * kHeight; ++i) {  // blue, green, red, unused
        const uint8_t rgb[3] = {g_pixels[i * 4 + 2], g_pixels[i * 4 + 1], g_pixels[i * 4]};
        std::fwrite(rgb, 1, 3, out);
    }
    std::fclose(out);
    std::fflush(nullptr);
    std::_Exit(0);  // don't wait for the interface's background threads
}
