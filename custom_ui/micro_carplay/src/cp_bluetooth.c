/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_bluetooth.h"

#include <dbus/dbus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define BUS "unix:path=/var/run/dbus/system_bus_socket"
#define BLUEZ "org.bluez"
#define ADAPTER "/org/bluez/hci0"
#define WAIT_MS 5000

#define SERVER_UUID "00000000-deca-fade-deca-deafdecacaff"
#define CLIENT_UUID "00000000-deca-fade-deca-deafdecacafe"
#define CARPLAY_UUID "ec884348-cd41-40a2-9727-575d50bf1fd3"

#define RECORD(uuid, channel, name)                                                                         \
    "<?xml version=\"1.0\" encoding=\"UTF-8\" ?><record>"                                                   \
    "<attribute id=\"0x0001\"><sequence><uuid value=\"" uuid "\" /></sequence></attribute>"                 \
    "<attribute id=\"0x0002\"><uint32 value=\"0x00000000\" /></attribute>"                                  \
    "<attribute id=\"0x0004\"><sequence><sequence><uuid value=\"0x0100\" /></sequence>"                     \
    "<sequence><uuid value=\"0x0003\" /><uint8 value=\"" channel "\" /></sequence></sequence></attribute>"  \
    "<attribute id=\"0x0005\"><sequence><uuid value=\"0x1002\" /></sequence></attribute>"                   \
    "<attribute id=\"0x0008\"><uint8 value=\"0xff\" /></attribute>"                                         \
    "<attribute id=\"0x0009\"><sequence><sequence><uuid value=\"0x1101\" /><uint16 value=\"0x0100\" />"     \
    "</sequence></sequence></attribute>"                                                                    \
    "<attribute id=\"0x0100\"><text value=\"" name "\" /></attribute></record>"

/* Same services and channels as LIVI. Android Auto has channel 1. */
static const struct profile {
    const char *path, *uuid, *role, *record;
    uint16_t channel;
} PROFILES[] = {
    {"/carplay/iap_server", SERVER_UUID, "server", RECORD(SERVER_UUID, "0x03", "Wireless iAP"), 3},
    {"/carplay/iap_client", CLIENT_UUID, "client", NULL, 0},
    {"/carplay/service", CARPLAY_UUID, "server", RECORD(CARPLAY_UUID, "0x04", "CarPlay"), 0},
};
#define PROFILE_COUNT (sizeof(PROFILES) / sizeof(PROFILES[0]))

/* Takes over msg. NULL if it failed, after saying why. */
static DBusMessage *call(cp_bluetooth *b, DBusMessage *msg, const char *what) {
    DBusError e = DBUS_ERROR_INIT;
    DBusMessage *reply = dbus_connection_send_with_reply_and_block(b->bus, msg, WAIT_MS, &e);
    dbus_message_unref(msg);
    if (!reply) {
        fprintf(stderr, "[cp] Bluetooth: %s: %s\n", what, e.message);
        dbus_error_free(&e);
    }
    return reply;
}

/* A property of the adapter. Its value is where `value` points. */
static DBusMessage *property(cp_bluetooth *b, const char *name, DBusMessageIter *value) {
    const char *iface = "org.bluez.Adapter1";
    DBusMessageIter it;
    DBusMessage *msg = dbus_message_new_method_call(BLUEZ, ADAPTER, "org.freedesktop.DBus.Properties", "Get");
    dbus_message_append_args(msg, DBUS_TYPE_STRING, &iface, DBUS_TYPE_STRING, &name, DBUS_TYPE_INVALID);
    DBusMessage *reply = call(b, msg, name);
    if (!reply) return NULL;
    if (!dbus_message_iter_init(reply, &it) || dbus_message_iter_get_arg_type(&it) != DBUS_TYPE_VARIANT) {
        dbus_message_unref(reply);
        return NULL;
    }
    dbus_message_iter_recurse(&it, value);
    return reply;
}

static void new_connection(cp_bluetooth *b, DBusMessage *msg) {
    const char *device = "";
    char phone[18] = "";
    int fd = -1;
    dbus_message_get_args(msg, NULL, DBUS_TYPE_OBJECT_PATH, &device, DBUS_TYPE_UNIX_FD, &fd, DBUS_TYPE_INVALID);
    const char *mac = strstr(device, "/dev_");
    if (mac) snprintf(phone, sizeof(phone), "%s", mac + 5);
    for (char *c = phone; *c; c++)
        if (*c == '_') *c = ':';
    if (fd >= 0) b->connected(b->ctx, fd, phone);
}

static DBusHandlerResult on_message(DBusConnection *bus, DBusMessage *msg, void *ctx) {
    DBusMessage *reply;
    if (dbus_message_is_method_call(msg, "org.bluez.Profile1", "NewConnection"))
        new_connection(ctx, msg);
    else if (!dbus_message_is_method_call(msg, "org.bluez.Profile1", "RequestDisconnection") &&
             !dbus_message_is_method_call(msg, "org.bluez.Profile1", "Release"))
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    reply = dbus_message_new_method_return(msg);
    dbus_connection_send(bus, reply, NULL);
    dbus_message_unref(reply);
    return DBUS_HANDLER_RESULT_HANDLED;
}

bool cp_bluetooth_open(cp_bluetooth *b, void (*connected)(void *, int, const char *), void *ctx) {
    static const DBusObjectPathVTable table = {.message_function = on_message};
    const char *bus = getenv("DBUS_SYSTEM_BUS_ADDRESS"), *address;
    DBusError e = DBUS_ERROR_INIT;
    DBusMessageIter value;
    memset(b, 0, sizeof(*b));
    b->connected = connected;
    b->ctx = ctx;
    b->bus = dbus_connection_open_private(bus ? bus : BUS, &e);
    if (!b->bus || !dbus_bus_register(b->bus, &e)) {
        fprintf(stderr, "[cp] Bluetooth: no D-Bus: %s\n", e.message);
        dbus_error_free(&e);
        cp_bluetooth_close(b);
        return false;
    }
    dbus_connection_set_exit_on_disconnect(b->bus, FALSE);
    for (size_t i = 0; i < PROFILE_COUNT; i++) dbus_connection_register_object_path(b->bus, PROFILES[i].path, &table, b);
    DBusMessage *reply = property(b, "Address", &value);
    if (!reply || dbus_message_iter_get_arg_type(&value) != DBUS_TYPE_STRING) {
        if (reply) dbus_message_unref(reply);
        cp_bluetooth_close(b);
        return false;
    }
    dbus_message_iter_get_basic(&value, &address);
    snprintf(b->address, sizeof(b->address), "%s", address);
    dbus_message_unref(reply);
    return true;
}

static void option(DBusMessageIter *dict, const char *name, int type, const void *value) {
    const char signature[2] = {(char)type, 0};
    DBusMessageIter entry, variant;
    dbus_message_iter_open_container(dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &name);
    dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, signature, &variant);
    dbus_message_iter_append_basic(&variant, type, value);
    dbus_message_iter_close_container(&entry, &variant);
    dbus_message_iter_close_container(dict, &entry);
}

static bool offer(cp_bluetooth *b, const struct profile *p) {
    const dbus_bool_t yes = TRUE, no = FALSE;
    DBusMessageIter it, dict;
    DBusMessage *msg = dbus_message_new_method_call(BLUEZ, "/org/bluez", "org.bluez.ProfileManager1", "RegisterProfile");
    dbus_message_iter_init_append(msg, &it);
    dbus_message_iter_append_basic(&it, DBUS_TYPE_OBJECT_PATH, &p->path);
    dbus_message_iter_append_basic(&it, DBUS_TYPE_STRING, &p->uuid);
    dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, "{sv}", &dict);
    option(&dict, "Role", DBUS_TYPE_STRING, &p->role);
    if (p->channel) option(&dict, "Channel", DBUS_TYPE_UINT16, &p->channel);
    if (p->record) {
        option(&dict, "ServiceRecord", DBUS_TYPE_STRING, &p->record);
        option(&dict, "RequireAuthentication", DBUS_TYPE_BOOLEAN, &no);
        option(&dict, "RequireAuthorization", DBUS_TYPE_BOOLEAN, &no);
    } else {
        option(&dict, "AutoConnect", DBUS_TYPE_BOOLEAN, &yes);
        option(&dict, "RequireAuthentication", DBUS_TYPE_BOOLEAN, &yes);
    }
    dbus_message_iter_close_container(&it, &dict);
    DBusMessage *reply = call(b, msg, p->path);
    if (reply) dbus_message_unref(reply);
    return reply != NULL;
}

bool cp_bluetooth_offer(cp_bluetooth *b) {
    bool ok = true;
    for (size_t i = 0; i < PROFILE_COUNT; i++) ok = offer(b, &PROFILES[i]) && ok;
    return ok;
}

bool cp_bluetooth_offered(cp_bluetooth *b) {
    DBusMessageIter value, item;
    unsigned found = 0;
    DBusMessage *reply = property(b, "UUIDs", &value);
    if (!reply) return false;
    if (dbus_message_iter_get_arg_type(&value) == DBUS_TYPE_ARRAY) {
        dbus_message_iter_recurse(&value, &item);
        for (; dbus_message_iter_get_arg_type(&item) == DBUS_TYPE_STRING; dbus_message_iter_next(&item)) {
            const char *uuid;
            dbus_message_iter_get_basic(&item, &uuid);
            if (strcasecmp(uuid, SERVER_UUID) == 0) found |= 1;
            if (strcasecmp(uuid, CARPLAY_UUID) == 0) found |= 2;
        }
    }
    dbus_message_unref(reply);
    return found == 3;
}

int cp_bluetooth_fd(cp_bluetooth *b) {
    int fd = -1;
    dbus_connection_get_unix_fd(b->bus, &fd);
    return fd;
}

bool cp_bluetooth_run(cp_bluetooth *b) {
    if (!dbus_connection_read_write(b->bus, 0)) return false;
    while (dbus_connection_dispatch(b->bus) == DBUS_DISPATCH_DATA_REMAINS) {}
    return dbus_connection_get_is_connected(b->bus);
}

void cp_bluetooth_disconnect(cp_bluetooth *b, const char *phone) {
    char path[] = "/org/bluez/hci0/dev_00_00_00_00_00_00";
    unsigned m[6];
    int end = 0;
    if (sscanf(phone, "%2x:%2x:%2x:%2x:%2x:%2x%n", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &end) != 6 || phone[end]) return;
    snprintf(path + sizeof(path) - 18, 18, "%02X_%02X_%02X_%02X_%02X_%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    DBusMessage *msg = dbus_message_new_method_call(BLUEZ, path, "org.bluez.Device1", "Disconnect");
    dbus_message_set_no_reply(msg, TRUE);
    dbus_connection_send(b->bus, msg, NULL);
    dbus_connection_flush(b->bus);
    dbus_message_unref(msg);
}

void cp_bluetooth_close(cp_bluetooth *b) {
    if (!b->bus) return;
    dbus_connection_close(b->bus);
    dbus_connection_unref(b->bus);
    b->bus = NULL;
}
