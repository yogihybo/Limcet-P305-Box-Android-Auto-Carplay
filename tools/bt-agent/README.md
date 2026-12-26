# bt-agent (BlueZ pairing)

Accepts pairing requests for BlueZ (`NoInputNoOutput`). Started by `custom_ui`.

It also offers a music link (A2DP) without playing it: phones only start Android Auto once a sound link connects.
`custom_ui` drops that link when Android Auto is running. Until 1.0.1, bt-agent kept it open and played it.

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
