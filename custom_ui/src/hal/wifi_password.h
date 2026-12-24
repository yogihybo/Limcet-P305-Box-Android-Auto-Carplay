#pragma once

#include <string>

namespace hal {

// The access point's current password, or "" if it hasn't been made yet. Only reads a
// small file, so it's safe on the UI thread. micro_aap/src/aap_wifi_password.c owns it.
std::string wifi_password();

// The access point's name, from the settings it's started with.
std::string wifi_name();

// Make a new password, and restart the access point if it's running so that it takes
// effect. Disconnects anything on the Wi-Fi. Slow: never call it on the UI thread.
void renew_wifi_password();

}  // namespace hal
