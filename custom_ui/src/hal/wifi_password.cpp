#include "hal/wifi_password.h"

#include "core/log_timing.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>

namespace hal {

std::string wifi_password() {
    // Same places, in the same order, as aap_wifi_password.c.
    for (const char * path : {"/data/wifi_password", "/tmp/wifi_password"}) {
        std::ifstream f(path);
        std::string line;
        if (std::getline(f, line) && line.size() >= 8) return line;
    }
    return "";
}

std::string wifi_name() {
    std::ifstream f("/etc/hostapd/hostapd-custom_ui.conf");
    std::string line;
    while (std::getline(f, line)) {
        if (line.compare(0, 5, "ssid=") == 0) return line.substr(5);
    }
    return "";
}

void renew_wifi_password() {
    static std::mutex one_at_a_time;
    std::lock_guard<std::mutex> lock(one_at_a_time);

    if (std::system("/usr/bin/androidauto-sidecar --new-wifi-password >/dev/null 2>&1") != 0) {
        std::printf("%s [HAL:WIFI] could not make a new Wi-Fi password\n", core::log_timestamp().c_str());
        return;
    }
    std::printf("%s [HAL:WIFI] new Wi-Fi password saved\n", core::log_timestamp().c_str());
    if (std::system("pidof hostapd >/dev/null 2>&1") == 0) {
        std::system("/etc/wifi_ap_down.sh >/dev/null 2>&1; sleep 1; /etc/wifi_ap.sh >/dev/null 2>&1");
    }
}

}  // namespace hal
