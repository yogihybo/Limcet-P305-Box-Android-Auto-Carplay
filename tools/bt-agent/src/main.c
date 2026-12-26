/*
 * bt-agent: accepts Bluetooth pairing requests for BlueZ (org.bluez.Agent1, NoInputNoOutput).
 *
 * It doesn't offer Bluetooth music on purpose. Android Auto's sound goes over Wi-Fi, and calls
 * and other sound belong to the car's own head unit.
 */

#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <dbus/dbus.h>

#define AGENT_PATH "/org/bluez/agent"
#define AGENT_INTERFACE "org.bluez.Agent1"

static DBusHandlerResult agent_filter(DBusConnection *conn, DBusMessage *msg, void *user_data)
{
    const char *iface = dbus_message_get_interface(msg);
    const char *member = dbus_message_get_member(msg);

    if (!iface || strcmp(iface, AGENT_INTERFACE) != 0 || !member)
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;

    DBusMessage *reply = NULL;

    if (strcmp(member, "RequestPinCode") == 0) {
        const char *pin = "0000";
        reply = dbus_message_new_method_return(msg);
        dbus_message_append_args(reply, DBUS_TYPE_STRING, &pin, DBUS_TYPE_INVALID);
    } else if (strcmp(member, "RequestPasskey") == 0) {
        uint32_t passkey = 0;
        reply = dbus_message_new_method_return(msg);
        dbus_message_append_args(reply, DBUS_TYPE_UINT32, &passkey, DBUS_TYPE_INVALID);
    } else if (strcmp(member, "DisplayPinCode") == 0 ||
               strcmp(member, "DisplayPasskey") == 0 ||
               strcmp(member, "RequestConfirmation") == 0 ||
               strcmp(member, "RequestAuthorization") == 0 ||
               strcmp(member, "AuthorizeService") == 0) {
        reply = dbus_message_new_method_return(msg);
    } else if (strcmp(member, "Cancel") == 0 || strcmp(member, "Release") == 0) {
        reply = dbus_message_new_method_return(msg);
    }

    if (reply) {
        dbus_connection_send(conn, reply, NULL);
        dbus_connection_flush(conn);
        dbus_message_unref(reply);
    }

    return DBUS_HANDLER_RESULT_HANDLED;
}

static const DBusObjectPathVTable agent_vtable = {
    .message_function = agent_filter,
};

static int register_agent(DBusConnection *conn)
{
    static int agent_path_registered = 0;
    if (!agent_path_registered) {
        if (!dbus_connection_register_object_path(conn, AGENT_PATH, &agent_vtable, NULL)) {
            fprintf(stderr, "[BT:AGENT] Failed to register object path %s\n", AGENT_PATH);
            return 0;
        }
        agent_path_registered = 1;
    }

    DBusError err;
    dbus_error_init(&err);

    DBusMessage *msg = dbus_message_new_method_call("org.bluez", "/org/bluez",
                                                    "org.bluez.AgentManager1", "RegisterAgent");
    if (!msg) return 0;

    const char *path = AGENT_PATH;
    const char *capability = "NoInputNoOutput";
    dbus_message_append_args(msg,
                             DBUS_TYPE_OBJECT_PATH, &path,
                             DBUS_TYPE_STRING, &capability,
                             DBUS_TYPE_INVALID);

    DBusMessage *reply = dbus_connection_send_with_reply_and_block(conn, msg, 3000, &err);
    dbus_message_unref(msg);
    if (!reply) {
        if (!dbus_error_has_name(&err, "org.freedesktop.DBus.Error.ServiceUnknown") &&
            !dbus_error_has_name(&err, "org.bluez.Error.AlreadyExists")) {
            fprintf(stderr, "[BT:AGENT] RegisterAgent failed: %s\n", err.message ? err.message : "unknown");
        }
        dbus_error_free(&err);
        return 0;
    }
    dbus_message_unref(reply);

    msg = dbus_message_new_method_call("org.bluez", "/org/bluez",
                                        "org.bluez.AgentManager1", "RequestDefaultAgent");
    if (!msg) return 0;

    dbus_message_append_args(msg,
                             DBUS_TYPE_OBJECT_PATH, &path,
                             DBUS_TYPE_INVALID);

    reply = dbus_connection_send_with_reply_and_block(conn, msg, 3000, &err);
    dbus_message_unref(msg);
    if (!reply) {
        if (!dbus_error_has_name(&err, "org.freedesktop.DBus.Error.ServiceUnknown")) {
            fprintf(stderr, "[BT:AGENT] RequestDefaultAgent failed: %s\n", err.message ? err.message : "unknown");
        }
        dbus_error_free(&err);
        return 0;
    }
    dbus_message_unref(reply);

    printf("[BT:AGENT] Successfully registered as default NoInputNoOutput BlueZ Agent\n");
    return 1;
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    signal(SIGPIPE, SIG_IGN);

    if (getenv("DBUS_SYSTEM_BUS_ADDRESS") == NULL) {
        if (access("/var/run/run/dbus/system_bus_socket", F_OK) == 0) {
            setenv("DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/var/run/run/dbus/system_bus_socket", 1);
        } else if (access("/var/run/dbus/system_bus_socket", F_OK) == 0) {
            setenv("DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/var/run/dbus/system_bus_socket", 1);
        }
    }

    DBusError err;
    dbus_error_init(&err);
    DBusConnection *conn = NULL;

    // Retry connecting to D-Bus system bus
    for (int retry = 0; retry < 30; ++retry) {
        conn = dbus_bus_get(DBUS_BUS_SYSTEM, &err);
        if (conn) break;
        dbus_error_free(&err);
        dbus_error_init(&err);
        usleep(500000); // 500ms
    }

    if (!conn) {
        fprintf(stderr, "[BT:AGENT] Failed to connect to system bus: %s\n", err.message ? err.message : "unknown");
        dbus_error_free(&err);
        return 1;
    }

    // Retry registering agent until bluetoothd is active on D-Bus
    int agent_registered = 0;
    for (int retry = 0; retry < 60; ++retry) {
        if (register_agent(conn)) {
            agent_registered = 1;
            break;
        }
        usleep(500000); // 500ms
    }

    if (!agent_registered) {
        fprintf(stderr, "[BT:AGENT] Failed to register agent after retries\n");
        return 1;
    }

    printf("[BT:AGENT] Waiting for pairing requests\n");

    while (dbus_connection_read_write_dispatch(conn, -1)) {
        // Event loop running
    }

    return 0;
}
