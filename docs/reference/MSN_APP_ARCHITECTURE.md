# MsnCoreApp Process Architecture

How the head unit's Qt/QWS application, its `dlopen`'d feature plugins, external protocol daemons, and shared hardware-abstraction libraries fit together on the ARK1668 / Limcet P306 platform.

## Process & IPC Flowchart

```mermaid
flowchart TD
    subgraph Band1["01 MsnCoreApp Main Process (Qt 4.7.4 QWS — Single PID)"]
        MainApp["MsnCoreApp<br/>/usr/bin/MsnCoreApp"]
        Commons["libMsnCommons.so<br/>MsnIniConfig · ArkUtils · ArkDbus"]
        pLauncher["libLauncher-Box.so<br/>(Plugin 10 — Main UI / Launcher)"]
        pSetting["libSetting.so<br/>(Plugin 8 — Settings / Factory Menu)"]
        pCarAuto["libMsnCarAuto.so<br/>(Plugin 13 — Android Auto UI)"]
        pCarPlay["libMsnCarPlay.so<br/>(Plugin 4 — Apple CarPlay UI)"]
        pReversing["libCarReversing.so<br/>(Plugin 12 — Reversing Camera Overlay)"]
        pBT["libBlueTooth.so<br/>(Plugin 3 — Bluetooth Pairing/HFP UI)"]
        pCanBus["libCanBus.so<br/>(Plugin 400 — CAN Signal Bridge)"]
        pMcu["libMcuCenter.so<br/>(Plugin 401 — MCU Adapter BoxP300)"]
        pSound["libMsnSound.so<br/>(Plugin 403 — Sound / ALSA Mixer)"]
    end

    subgraph Band2["02 IPC & Transport"]
        DBusDaemon["dbus-daemon<br/>Session Bus & Service Activation"]
        UNIXSock["AF_UNIX Domain Sockets<br/>ArkUtils::open_local_socket"]
        UARTLinks["UART Serial Links<br/>ttyHS0 (MCU) · ttyHS1 (BT)"]
    end

    subgraph Band3["03 Protocol Daemons (External Processes)"]
        SinkDaemon["sink<br/>com.arkmicro.auto (Android Auto Engine)"]
        CarPlayDaemon["carplay<br/>com.arkmicro.carplay (CarPlay Engine)"]
        BluewareDaemon["blueware<br/>HFP / A2DP Stack & AT Interface"]
        HostapdDaemon["hostapd + udhcpd<br/>carplay_wifi AP Provider"]
    end

    subgraph Band4["04 Shared HAL & Middleware"]
        libArkCmn["libarkcmn.so<br/>arkapi_* ioctl wrapper"]
        libGAL["libGAL.so<br/>Vivante GC GPU DirectFB Backend"]
        libMFC["libmfc.so<br/>Hantro DWL H.264 Video Decode"]
        libQExt["libqextserialport.so<br/>Serial Port Abstraction"]
    end

    subgraph Band5["05 Kernel Drivers & Device Nodes"]
        DevFB["/dev/fb0 - /dev/fb4<br/>ark1668_lcdfb (OSD & Video Layers)"]
        DevHX170["/dev/hx170dec<br/>Hantro G1 Video Decoder"]
        DevDVR["/dev/dvr<br/>ITU-656 Camera Capture"]
        DevTTYHS0["/dev/ttyHS0<br/>ark-hsuart (MCU Link)"]
        DevTTYHS1["/dev/ttyHS1<br/>ark-hsuart (Bluetooth Module)"]
        DevALSA["ALSA / I2S<br/>i2s-dac / i2s-adc ↔ BD37033"]
        DevTouch["/dev/input/event0<br/>ark1680_ts Resistive Touch"]
        DevWlan["wlan0<br/>RTL8811CU / RTL8821CU USB WiFi"]
    end

    %% In-process dynamic loading
    MainApp --- Commons
    MainApp --- pLauncher
    MainApp --- pSetting
    MainApp --- pCarAuto
    MainApp --- pCarPlay
    MainApp --- pReversing
    MainApp --- pBT
    MainApp --- pCanBus
    MainApp --- pMcu
    MainApp --- pSound

    %% D-Bus Service Activation
    pCarAuto -->|D-Bus StartService| DBusDaemon
    pCarPlay -->|D-Bus StartService| DBusDaemon
    DBusDaemon -->|Spawns| SinkDaemon
    DBusDaemon -->|Spawns| CarPlayDaemon

    %% Local Domain Sockets
    pCarAuto <===>|AF_UNIX Socket (Control)| UNIXSock
    UNIXSock <===> SinkDaemon
    pCarPlay <===>|AF_UNIX Socket (Control)| UNIXSock
    UNIXSock <===> CarPlayDaemon

    %% Video Decode Pipeline
    SinkDaemon ===>|Decode H.264| libMFC
    libMFC ===>|ioctl| DevHX170
    SinkDaemon ===>|Render Video Plane| DevFB
    CarPlayDaemon ===>|Render Video Plane| DevFB

    %% GUI & Display Rendering
    MainApp -.->|DirectFB / fbdev| libGAL
    libGAL -.->|2D/3D GPU Compose| DevFB
    pSetting --->|arkapi_* ioctl| libArkCmn
    libArkCmn ---> DevFB

    %% Camera Overlay
    pReversing --->|Video Switch & Capture| libArkCmn
    libArkCmn ---> DevDVR

    %% MCU & Vehicle I/O
    pMcu ===>|Serial Packets| libQExt
    libQExt ===> UARTLinks
    UARTLinks ===> DevTTYHS0

    %% Bluetooth & WiFi Orchestration
    pBT ===>|AT Commands| BluewareDaemon
    pCarAuto ===>|Trigger BT Pairing| BluewareDaemon
    BluewareDaemon ===> DevTTYHS1
    pCarAuto ===>|Start AP| HostapdDaemon
    HostapdDaemon ===> DevWlan

    %% Audio Subsystem
    pSound --->|ALSA Mixer / EQ| DevALSA
    SinkDaemon --->|Media Audio PCM| DevALSA
    BluewareDaemon --->|Call / HFP Audio| DevALSA

    %% Input Events
    DevTouch ===>|Touch Coordinates| pLauncher

    %% Styling
    classDef core fill:#d4edda,stroke:#28a745,color:#155724
    classDef daemon fill:#fff3cd,stroke:#e0a800,color:#856404
    classDef hal fill:#d1ecf1,stroke:#17a2b8,color:#0c5460
    classDef driver fill:#f8d7da,stroke:#dc3545,color:#721c24

    class MainApp,Commons core
    class SinkDaemon,CarPlayDaemon,BluewareDaemon,HostapdDaemon daemon
    class libArkCmn,libGAL,libMFC,libQExt hal
    class DevFB,DevHX170,DevDVR,DevTTYHS0,DevTTYHS1,DevALSA,DevTouch,DevWlan driver
```

---

## Architectural Insights

### 1. Unified Single-Process Plugin Architecture
- All UI surfaces (`libLauncher-Box.so`, `libSetting.so`, `libMsnCarAuto.so`, `libMsnCarPlay.so`) run inside **`MsnCoreApp`** under a single PID via `dlopen()`.
- They share one Qt event loop and render to a shared surface. Switching views is an in-process widget swap.

### 2. D-Bus Service Activation & Socket Protocol
- Heavy protocol work (Android Auto, Apple CarPlay) is isolated into separate helper daemons (`sink`, `carplay`).
- `MsnCoreApp` triggers their startup via `dbus-daemon` service activation (`com.arkmicro.auto`, `com.arkmicro.carplay`).
- Once active, high-speed binary control passes over an `AF_UNIX` local socket (`ArkUtils::open_local_socket`).

### 3. Hardware Video Decode & Plane Direct Blitting
- Android Auto / CarPlay H.264 video frames decoded by the external daemon are processed by the SoC's hardware **Hantro G1** IP block via `libmfc.so` (`/dev/hx170dec`).
- Video frames are blitted directly onto hardware overlay planes (`VIDEO_LAYER1`/`VIDEO_LAYER2`) in `ark1668_lcdfb` (`/dev/fb1`/`/dev/fb2`), avoiding Qt rendering overhead.

### 4. Direct Serial MCU Communication
- Vehicle signals (CAN bus keys, reverse state, ignition) bypass D-Bus and are received directly by `libMcuCenter.so` over `/dev/ttyHS0` at 115200 baud.
- Bluetooth communication (`blueware`) uses standard AT commands over high-speed serial `/dev/ttyHS1` at 1.5 Mbps.

## The three software stacks

The device runs three distinct software stacks depending on which boot path is active (see [Choose Your Path](../guide/DEVICE_GUIDE.md#choose-your-path) above): the stock 3.4-kernel firmware as shipped, this project's new-kernel port still running the stock Qt UI, and the same new-kernel port running [`custom_ui/`](../../custom_ui/README.md) instead. The bootloader/kernel/rootfs move together as one unit in the last two columns — the real fork in the stack is at the UI/application layer, where `custom_ui` replaces most driver libraries with its own HAL rather than reusing the stock `.so`s.

| Component | Stock | New U-Boot + Kernel, Stock UI | New U-Boot + Kernel, Custom UI |
|-----------|-------|-------------------------------|----------------------------------|
| Product identity | `ProductId=Limcet-P306` (`MsnProductInfo.ini`) | unchanged | unchanged |
| Boot ROM | SoC mask ROM, fixed-function, not user-modifiable — loads `Nboot` from NAND `0x000000` | unchanged | unchanged |
| S-Loader — Nboot | `Nboot.bin`, 128 KB, NAND `0x000000` (MTD0) — proprietary, closed source | unchanged — **never flash via SD**, corruption bricks the board and requires JTAG to recover | same as previous column |
| S-Loader — Stepldr | `Stepldr.bin` — proprietary, closed source; initializes DDR3, checks the SD card FAT32 partition (p1) for `UBOOT.BIN` before falling back to NAND `0x020000`, and validates a 96-byte ARK header (magic `0x12345678`) before accepting any U-Boot binary | unchanged — the same binary chainloads both stock and this project's custom U-Boot; the header is injected into the custom build via `build_tools/inject_ark_header.py` so Stepldr accepts it | same as previous column |
| Bootloader | U-Boot 2012.10 — proprietary board port, closed source | U-Boot 2018.07 — `ark1668_limcet_p305` board port, built from `linux-arkmicro` source (§7.0) | same as previous column |
| Kernel | Linux 3.4.0 | Linux 4.19.192, built from `linux-arkmicro` source | same as previous column |
| Root filesystem | BusyBox 1.25.0-based | BusyBox 1.30.1, rebuilt from source (~390 applets, incl. `/sbin/init`) — the "static" rootfs (`stock/firmware_overlay/`) | **separate Buildroot-based rootfs** (`image/rootfs/` + `image/build.sh`) — not the static rootfs used by the other two columns |
| UI framework | Qt 4.7.4 (QWS + DirectFB/fbdev), closed-source `MsnCoreApp` | unchanged — stock Qt UI runs unmodified on the new kernel | **LVGL v9** (C, open source) — CPU compositing direct to `/dev/fb0`, no DirectFB or GPU/EGL dependency |
| Main application | `MsnCoreApp` — head-unit UI, settings, USB auto-copy mechanism | unchanged (stock binary reused) | replaced by [`custom_ui/`](../../custom_ui/README.md) (C++17) + sidecars: `androidauto-sidecar` (`micro_aap`, own from-scratch AAP implementation) and `carplay-sidecar` (talks to the vendor's `sink` binary over D-Bus, reusing its licensed MFi auth) |
| GPU driver/lib | `galcore.ko` + `libGAL.so` (Vivante, vendor-shipped) | `galcore.ko` 6.2.4.p1.8 + matched `libGAL.so`, rebuilt for 4.19.192 — background: [§1.1](HARDWARE_AND_SOC_REFERENCE.md), [§1.5](AUDIO_SUBSYSTEM_INVESTIGATION.md) | **not used** — LVGL's CPU compositing has no GPU/DirectFB dependency at all |
| Video decode | `libmfc.so` (Hantro `hx170dec` userspace API) | unchanged — background: [§1.1](HARDWARE_AND_SOC_REFERENCE.md) | unchanged — still `libmfc.so`/`/dev/hx170dec`, reused via `custom_ui`'s own `hal/video_layer.cpp` wrapper rather than reimplemented |
| Audio control | `libMsnSound.so` (`Sound_BD37033`/`Sound_PT2312`/`Sound_MCU` backends, selected via `SoundType`) | unchanged — background: [§1.5](AUDIO_SUBSYSTEM_INVESTIGATION.md), [§1.6](BD37033.md) | **not used** — own `hal/audio.cpp` drives ALSA directly (`amixer`/softmaster controls) plus a system-wide LADSPA EQ/loudness plugin (`ladspa_eq/`) |
| MCU protocol | `libMcuCenter.so` (`McuType=6`, `MCUAdapter_BoxP300`, over `/dev/ttyHS0`) | unchanged — background: [§1.3](../archive/MCU_ADAPTERS.md) | **not used** — own `hal/mcu_input.cpp`/`knob.cpp`/`touch.cpp` reimplement the same reverse-engineered protocol directly against `/dev/ttyHS0`, hardware-confirmed responsive |
| CAN adapter SDK | `libCanBus.so` — multi-vendor CAN decoder-box SDK; unused on this device (`CanType=0`, decoding done by the MCU instead) | unchanged — background: [§1.2](CANBUS.md) | still unused — CAN decode stays on the MCU either way; SWC key events arrive over the same UART link the MCU-protocol row covers |
| Bluetooth chip/stack | `rtkbt` userspace stack (Realtek / Feasycom `blueware`), over `/dev/ttyHS1` | unchanged — stock `blueware`/`rtkbt` stack runs with recovered firmware blobs (§1.4) | **BlueZ 5.66** + kernel `hci0` (via `rtk_hciattach` 3-Wire H5 @ 1.5 Mbps, `bluetoothd`, A2DP/AVRCP/PAN, D-Bus `org.bluez`) — hardware-confirmed functional and used **in production** for wireless Android Auto's RFCOMM pairing (`hal/bluez_aa_profile.cpp`, `Profile1`/`NewConnection` fd-passing), which required rebuilding a real static `dbus-daemon` 1.14.10 (stock's is D-Bus 1.0.2 with no fd-passing support at all — `tools/bluetoothd-test/`). Background: [`docs/reference/BLUEZ_AND_KERNEL_BLUETOOTH.md`](BLUEZ_AND_KERNEL_BLUETOOTH.md), [§1.4](WIRELESS_AND_INIT.md) |
| WiFi driver | Vendor `rtl8811cu.ko` blob, one of 5 legacy-named modules probed in order by `/etc/wifi_ap.sh` (see [WiFi module detection](../guide/DEVICE_GUIDE.md#wifi-module-detection)) | **rebuilt from `linux-arkmicro` source for 4.19.192**, fixes a real regulatory bug: stock's driver defaulted to a `WORLDWIDE` channel plan that excludes 5GHz, patched via `rtw_country_code=US` — hardware-confirmed. Same driver/fix applies regardless of which UI runs on top | same as previous column |
| WiFi AP | `hostapd` + `udhcpd`, SSID `carplay_wifi` | unchanged — background: [§1.4](WIRELESS_AND_INIT.md) | same underlying `hostapd`/`udhcpd` AP, plus `custom_ui`'s own wireless-Android-Auto channel-plan orchestration (`micro_aap/src/aap_wifi_setup.c`) and SSID/password management surfaced in Settings |
| Remote access | none — serial console is receive-only once Linux boots | SSH (`/usr/bin/sshd`, OpenSSH 4.6p1, always-on with stock's existing password hash) + USB CDC-NCM networking baked in; telnet available on stock too via the USB auto-copy payload (§3.0) | **separate, off-by-default** SSH on the dynamic rootfs (empty-password or key-based login, toggled live from Settings — see [SSH Access (dynamic/`custom_ui` rootfs)](../guide/INSTALL.md#ssh-access) below) rather than always-on |

### MsnCoreApp and userspace diagram

```mermaid
flowchart TD
    subgraph S1["01 User & Vehicle Inputs (Hardware Nodes)"]
        TouchNode["/dev/input/event0 (ark1680_ts)<br/>*Unused on this board — SoC ADC dormant*"]
        MCUNode["/dev/ttyHS0 (ark-hsuart @ 38400)<br/>MCU Stream: Touch X/Y · CAN Keys (SWC) · Reverse Gear · Rotary Knob"]
        MediaNodes["Peripherals & Audio Nodes<br/>/dev/ttyHS1 (BT AT) · /dev/dvr (Cam) · ALSA I2S · wlan0"]
    end

    subgraph S2["02 Hardware Abstraction & Serial Transport (HAL)"]
        libQExt["libqextserialport.so<br/>MCU Serial Packet Framer & Parser"]
        libHAL["Core HAL & Acceleration<br/>libmfc.so (VPU Decode) · libGAL.so (GPU DirectFB) · libarkcmn.so (IOCTLs)"]
    end

    subgraph S3["03 Hardware Adapters & Event Dispatchers"]
        McuAdapter["libMcuCenter.so (Plugin 401) & libCanBus.so (Plugin 400)<br/>Decodes: Touch Coordinates (X/Y) · SWC Keys · Rotary Knob · Reverse State"]
        BTAdapter["libBlueTooth.so (Plugin 3) & libMsnSound.so (Plugin 403)<br/>BT Pairing / AT Control · ALSA Volume & Mixing"]
    end

    subgraph S4["04 Main Application & UI Plugins (Qt 4.7.4 QWS)"]
        MainApp["MsnCoreApp (/usr/bin/MsnCoreApp) & libMsnCommons.so"]
        UIPlugins["UI & Overlay Plugins<br/>libLauncher-Box.so (Launcher/Knob Focus) · libSetting.so · libCarReversing.so (Reverse Cam)"]
        ProjPlugins["Projection UI Plugins<br/>libMsnCarAuto.so (Android Auto UI) · libMsnCarPlay.so (CarPlay UI)"]
    end

    subgraph S5["05 IPC & Background Projection Daemons"]
        IPC["IPC Layer: dbus-daemon (Session Bus) · AF_UNIX Sockets"]
        Daemons["Projection Engines & Daemons<br/>sink (Android Auto) · carplay (Apple CarPlay) · blueware (BT) · hostapd (WiFi)"]
        DevFB["Display Plane: /dev/fb0 - /dev/fb4 (ark1668_lcdfb Video & OSD Layers)"]
    end

    %% Tier 1 -> Tier 2
    TouchNode -.->|Unused on this board| MainApp
    MCUNode ==>|Framed Binary Stream| libQExt
    MediaNodes <-->|AT Commands & Media Stream| libHAL

    %% Tier 2 -> Tier 3
    libQExt ==>|Parsed Packets| McuAdapter
    libHAL <-->|HAL Driver Links| BTAdapter

    %% Tier 3 -> Tier 4
    McuAdapter ==>|Touch Events & UI Taps| MainApp
    McuAdapter ==>|Reverse Signal Trigger| UIPlugins
    McuAdapter ==>|Knob Focus & Menu Ticks| UIPlugins
    McuAdapter ==>|CAN SWC Keys & Projection Touch| ProjPlugins
    BTAdapter <-->|Audio & Bluetooth State| MainApp

    %% Tier 4 -> Tier 5
    MainApp --- UIPlugins
    MainApp --- ProjPlugins
    ProjPlugins ==>|D-Bus Start & UNIX Control| IPC
    IPC ==>|Touch Injection & Key Events| Daemons
    Daemons ==>|H.264 Video & OSD Overlay| DevFB

    %% Styling
    classDef input fill:#fff3cd,stroke:#e0a800,color:#856404
    classDef hal fill:#d1ecf1,stroke:#17a2b8,color:#0c5460
    classDef adapter fill:#e2e3e5,stroke:#383d41,color:#1b1e21
    classDef app fill:#d4edda,stroke:#28a745,color:#155724
    classDef daemon fill:#f8d7da,stroke:#dc3545,color:#721c24
    classDef dormant fill:#f8f9fa,stroke:#6c757d,color:#6c757d,stroke-dasharray: 4 4

    class MCUNode,MediaNodes input
    class TouchNode dormant
    class libQExt,libHAL hal
    class McuAdapter,BTAdapter adapter
    class MainApp,UIPlugins,ProjPlugins app
    class IPC,Daemons,DevFB daemon
```
