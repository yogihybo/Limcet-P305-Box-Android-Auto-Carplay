#ifndef AAP_WIFI_PASSWORD_H
#define AAP_WIFI_PASSWORD_H

#include <stdbool.h>
#include <stddef.h>

/* The access point's password: random, made once per box, kept in
 * /data/wifi_password (or /tmp for this start only, if /data can't be written).
 * Everything else gets it from here:
 *   wifi_ap.sh      runs `androidauto-sidecar --wifi-password`
 *   the phone       is sent it over Bluetooth (main.c)
 *   Settings        reads the file, and runs `--new-wifi-password` */

#define AAP_WIFI_PASSWORD_MAX 64 /* 63 characters, the WPA2 limit, and the terminator */

/* Get the password, making one if there isn't a usable one. This can wait for the
 * kernel to have enough randomness just after startup, so never call it from the UI. */
bool aap_wifi_password_get(char out[AAP_WIFI_PASSWORD_MAX]);

/* Replace the password with a new one. The access point must then be restarted. */
bool aap_wifi_password_renew(char out[AAP_WIFI_PASSWORD_MAX]);

#endif
