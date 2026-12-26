# bt-agent (BlueZ pairing)

Accepts pairing requests for BlueZ (`NoInputNoOutput`). Started by `custom_ui`.

It played Bluetooth music (A2DP) until 1.0.1. That was removed: Android Auto's sound goes over Wi-Fi, and the
second sound link could take music away from the car's head unit.

## Purpose

Automotive head units require seamless Secure Simple Pairing (SSP) with phones without interactive PIN/passkey entry prompts. 

When a phone discovers and pairs with `Limcet Auto`:
1. `bluetoothd` calls `RequestConfirmation` / `RequestAuthorization` / `AuthorizeService` on the registered D-Bus Agent.
2. `bt-agent` receives the D-Bus method call on `/org/bluez/agent` and **immediately auto-approves** the pairing handshake.
3. The phone's Bluetooth pairing dialog completes instantaneously with 100% success (no "incorrect PIN or passkey" error).

## Source Code

- `src/main.c` — Connects to the system D-Bus, registers the `/org/bluez/agent` object implementing the `org.bluez.Agent1` interface, calls `RegisterAgent` and `RequestDefaultAgent`, and runs the non-blocking dispatch loop.

## Key Changes & Settings

1. **Auto-Detects Double-Run D-Bus Socket**: Automatically detects `/var/run/run/dbus/system_bus_socket` or `/var/run/dbus/system_bus_socket`.
2. **No Interactive Dependencies**: Runs without readline or terminal stdin requirements.

## Building

```sh
make
```
