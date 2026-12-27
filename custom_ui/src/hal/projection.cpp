#include "hal/projection.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

#include <sys/stat.h>
#include <unistd.h>

#include "core/config_store.h"
#include "core/log_timing.h"
#include "core/sized_thread.h"

namespace hal {

namespace {

constexpr Projection kAndroidAuto{"Android Auto", "androidauto-sidecar", "/tmp/androidauto-sidecar.sock", false};
constexpr Projection kCarPlay{"CarPlay", "carplay-sidecar", "/tmp/carplay-sidecar.sock", true};
constexpr const char * kCarPlayMark = "/tmp/carplay";  // made by carplay-sidecar during a session
constexpr auto kRestartDelay = std::chrono::seconds(5);

std::atomic<const Projection *> & selection() {
    static std::atomic<const Projection *> s{
        core::default_store().get_string("ProjectionType", "AndroidAuto", "General") == "CarPlay" ? &kCarPlay : &kAndroidAuto};
    return s;
}

std::string find_program(const Projection & p) {
    char exe[512];
    ssize_t len = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    std::string beside_us = len > 0 ? std::string(exe, static_cast<size_t>(len)) : "./custom_ui";
    beside_us.erase(beside_us.find_last_of('/') + 1);
    for (const std::string & dir : {std::string("/data/"), beside_us, std::string("./"), std::string("/usr/bin/")}) {
        std::string path = dir + p.program;
        if (access(path.c_str(), F_OK) == 0) return path;
    }
    return "";
}

void stop(const Projection & p, const char * signal) {
    std::system((std::string("killall ") + signal + p.program + " 2>/dev/null").c_str());
}

// Until the program ends.
void run(const Projection & p, const std::string & path) {
    stop(p, "-9 ");  // one that an earlier custom_ui left behind
    unlink(p.socket);
    chmod(path.c_str(), 0755);  // one copied to /data for a test may lack it
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    if (&selected_projection() != &p) return;
    // Android Auto's program switches Wi-Fi on when a phone comes, and off afterwards. CarPlay's needs it
    // to be there from the start.
    if (p.carplay && std::system("pidof hostapd >/dev/null 2>&1") != 0) {
        std::printf("%s [PHONE] Switching Wi-Fi on for CarPlay\n", core::log_timestamp().c_str());
        if (std::system("/etc/wifi_ap.sh >/dev/null 2>&1") != 0)
            std::fprintf(stderr, "%s [PHONE] Wi-Fi didn't start\n", core::log_timestamp().c_str());
        if (&selected_projection() != &p) return;
    }
    std::printf("%s [PHONE] Starting %s\n", core::log_timestamp().c_str(), path.c_str());
    FILE * out = popen((path + " 2>&1").c_str(), "r");
    if (!out) {
        std::fprintf(stderr, "%s [PHONE] Can't start %s\n", core::log_timestamp().c_str(), path.c_str());
        return;
    }
    char line[512];
    while (std::fgets(line, sizeof(line), out)) {
        line[std::strcspn(line, "\r\n")] = '\0';
        if (line[0]) std::printf("%s %s\n", core::log_timestamp().c_str(), line);
    }
    pclose(out);
    std::printf("%s [PHONE] %s ended\n", core::log_timestamp().c_str(), p.program);
}

std::mutex g_mutex;
bool g_started = false;

void supervise() {
    while (true) {
        const Projection & p = selected_projection();
        std::string path = find_program(p);
        if (path.empty())
            std::printf("%s [PHONE] %s isn't installed\n", core::log_timestamp().c_str(), p.program);
        else
            run(p, path);
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (&selected_projection() != &p) continue;
            if (path.empty() || !p.carplay) {
                g_started = false;
                return;
            }
        }
        std::this_thread::sleep_for(kRestartDelay);
    }
}

}  // namespace

const Projection & selected_projection() {
    return *selection().load(std::memory_order_acquire);
}

bool projection_installed() {
    return !find_program(selected_projection()).empty();
}

bool carplay_running() {
    return selected_projection().carplay && access(kCarPlayMark, F_OK) == 0;
}

void start_projection_program() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_started) return;
    g_started = true;
    core::SizedThread(core::kDefaultThreadStackSize, supervise).detach();
}

void select_projection(bool carplay) {
    const Projection & p = carplay ? kCarPlay : kAndroidAuto;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (selection().exchange(&p, std::memory_order_acq_rel) == &p) return;
    }
    core::default_store().set_string("ProjectionType", carplay ? "CarPlay" : "AndroidAuto", "General");
    core::default_store().save();
    std::printf("%s [PHONE] %s selected\n", core::log_timestamp().c_str(), p.name);
    core::SizedThread(core::kDefaultThreadStackSize, []() {
        // Twice: the other one may just be starting. Whatever is selected by then stays.
        for (int i = 0; i < 2; ++i) {
            stop(selected_projection().carplay ? kAndroidAuto : kCarPlay, "");
            start_projection_program();
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }).detach();
}

}  // namespace hal
