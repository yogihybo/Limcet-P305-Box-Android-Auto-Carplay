# Hardware Block Architecture

Hardware interconnect, pinmux, and bus layout diagram for the ARK1668 / Limcet Box P306 head unit. Cross-checked against the vendor reference schematic, board photos, and live hardware bus probes.

## Architecture Flowchart

```mermaid
flowchart TD
    subgraph Band1["01 Vehicle & External I/O"]
        DCDC["B+ / GND → DC-DC Converter<br/>+5V / +3V3 / +9V rails"]
        CANWire["CAN H / CAN L<br/>Vehicle CAN Bus Wiring"]
        VehicleSignals["ACC / ILL / SWC<br/>Ignition, Dimming, Steering Controls"]
        ISOAntenna["ISO Antenna Socket<br/>AM/FM Radio Input"]
        SpeakerWires["Speaker Wires<br/>FR± / FL± / RR± / RL±"]
        CamPower["CAM PWR<br/>Reversing Camera Power Feed"]
    end

    subgraph Band2["02 On-Board Support ICs"]
        MCU["MCU — STM32F105<br/>Vehicle I/O Hub (/dev/ttyHS0)"]
        CANTrx["CAN Transceiver<br/>NXP TJA1042"]
        Tuner["AM/FM Tuner<br/>I2C Control"]
        DSP["DSP / Tone Processor<br/>Audio EQ / Channel Mix"]
        VoiceProc["Voice Processor (Schematic Only)<br/>*Not populated on this board*"]
    end

    subgraph Band3["03 Application Processor"]
        ARKBrain["ARK1668 / ARK1680 SoC<br/>ARM Cortex-A5 · LCDC · Vivante GPU · Hantro hx170dec<br/>NAND/SDRAM Ctrl · Internal Audio ADC/DAC"]
    end

    subgraph Band4["04 Attached Peripheral ICs"]
        NAND["NAND Flash<br/>128 MiB SLC (TC58BVG0S3HTA00)"]
        SDRAM["SDRAM<br/>Nanya NT5CC128M16IP (DDR3)"]
        RN6752["RN6752 Video Decoder<br/>AHD/CVBS Camera @ I2C 0x2c"]
        ARK7116["ARK7116 Video Decoder<br/>*Reference design only — not populated*"]
        USBHost["USB Host / OTG<br/>USB0 (Ext/Gadget) / USB1 (WiFi)"]
        WiFi["RTL8811CU / RTL8821CU<br/>WiFi Module (via USB1 Host)"]
        BT["BT Module (FSC-BT8251)<br/>ttyHS1 @ 1.5M, GPIO91 Power"]
    end

    subgraph Band5["05 Output & Analog Endpoints"]
        TFT["TFT LCD Panel<br/>800×480 RGB888 / LVDS + Resistive Touch"]
        PowerAmp["Power Amp / Sound IC<br/>Rohm BD37033FV (I2C2 @ 0x40)"]
        Mic["Microphone Input<br/>SoC Internal sdadc / I2S-ADC"]
        Camera["Reversing Camera<br/>CVBS Analog Video Feed"]
    end

    %% Power Distribution
    DCDC ==>|Power Rails| ARKBrain
    DCDC ==>|Power Rails| MCU
    CamPower -.->|Power Feed| DCDC

    %% Vehicle & Radio to Support ICs
    CANWire <===>|CAN Bus| CANTrx
    CANTrx <===>|Rx/Tx Serial| MCU
    VehicleSignals ===>|Digital/Analog In| MCU
    ISOAntenna --->|RF Analog| Tuner
    Tuner -.->|I2C Control| MCU

    %% MCU to SoC
    MCU <===>|UART /dev/ttyHS0 38400 8N1| ARKBrain
    MCU -.->|I2C Control| DSP
    DSP --->|Analog Audio| PowerAmp
    PowerAmp ===>|Amplified Audio| SpeakerWires

    %% Voice Processor (Dormant) vs Real Mic Path
    VoiceProc -.->|Ref Schematic Only| Mic
    ARKBrain <--->|Real Path: SoC sdadc| Mic

    %% Memory & Storage
    ARKBrain <===>|Parallel NAND Bus| NAND
    ARKBrain <===>|DDR3 Bus| SDRAM

    %% Camera Video Decoder
    Camera --->|CVBS Analog Video| RN6752
    RN6752 ===>|ITU-656 Video Bus| ARKBrain
    ARKBrain <--->|I2C Control 0x2c| RN6752
    ARKBrain -.->|Ref Design Only| ARK7116

    %% Wireless & USB
    ARKBrain <===>|USB Bus (usb1)| WiFi
    ARKBrain <===>|UART /dev/ttyHS1 (1.5M)| BT
    ARKBrain <===>|USB Bus (usb0)| USBHost
    BT --->|Analog Mic / AEC| Mic

    %% Display & Audio Outputs
    ARKBrain ===>|RGB888 / LVDS Video| TFT
    TFT ===>|Resistive Touch (ADC 0xe4500000)| ARKBrain
    ARKBrain --->|I2S1 / Internal DAC| DSP

    %% Styling
    classDef core fill:#d4edda,stroke:#28a745,color:#155724
    classDef storage fill:#d1ecf1,stroke:#17a2b8,color:#0c5460
    classDef dormant fill:#f8f9fa,stroke:#6c757d,color:#6c757d,stroke-dasharray: 4 4
    classDef defaultNode fill:#fff3cd,stroke:#e0a800,color:#856404

    class ARKBrain,MCU core
    class NAND,SDRAM storage
    class VoiceProc,ARK7116 dormant
```

---

## Architectural Insights & Hardware Realities

### 1. Discrepancies with Vendor Reference Schematic
- **Camera Decoder:** The vendor reference schematic specifies an `ARK7116` decoder. This board actually populates an **RN6752** decoder at 7-bit I2C address `0x2c` (`dvr_rn6752@2c`).
- **Voice Processor:** The reference schematic indicates a dedicated SPI/I2S voice processor IC for acoustic echo cancellation (AEC). On this board, there is **no SPI bus** node or external voice IC. Echo cancellation is handled in software (`HFP_NREC=3` in `blueware`), and audio input routes through the SoC's internal ADC (`sdadc` / `i2s-adc`).
- **WiFi Module:** The reference schematic does not depict WiFi. On this board, a Realtek **RTL8811CU / RTL8821CU** module is connected internally over USB (`usb1`).

### 2. Microcontroller & Vehicle Bus
- **MCU Identification:** An **STM32F105RBT6** (ARM Cortex-M3) is visible on the board and communicates with the ARK1668 over `/dev/ttyHS0` (`0xe4f00000`, 38400 8N1).
- **CAN Bus Integration:** Steering wheel controls, reverse signal detection, ignition (ACC), and vehicle telemetry are decoded by the MCU directly from the vehicle's CAN bus via an **NXP TJA1042** transceiver and passed to the SoC via structured UART packets.

### 3. Display & Touchscreen Subsystem
- **Direct Touch Routing:** The 4-wire resistive touchscreen layer routes straight to the ARK1668 SoC's dedicated resistive touchscreen controller (`ark1680_ts.ko` @ `0xe4500000`), completely bypassing the MCU.
- **Display Output:** The video stream is driven via 24-bit RGB888 through an interposer board (`DC_FUJITSU_CON96P_REV_002`) to the factory LCD panel.

## Component details (DC_LIMCET_MB_REV_003)

The board running this firmware is a third-party **Limcet Box P306** aftermarket module, not a Toyota-made assembly — a piggyback unit that taps into the factory head unit's harness and vehicle bus instead of replacing it. The factory LCD cable plugs into the board, and a second cable runs from the board to the head unit's original LCD connector, intercepting the display path in between.

Hardware on the device has been identified by opening the device and reviewing the board and ICs.

| Component | Part | Role |
|-----------|------|------|
| SoC | ARK1668 (die marking; ARK1680 in firmware/software — same device) ARK1680 (ARM Cortex-A5) | Main applications processor |
| Video decoder | Hantro `hx170dec` (on-SoC IP block, VDEC0 @ `0xe0900000`) | Hardware H.264 decode for Android Auto/CarPlay video — `/dev/hx170dec`, driven via `libmfc.so` (see `tools/hx170-test/`). Background: [§1.1](HARDWARE_AND_SOC_REFERENCE.md) |
| GPU | Vivante GC-series (on-SoC IP block @ `0xe0f00000`, IRQ 32; exact GC model not yet identified) | 2D/3D acceleration — used on stock's 3.4 kernel too, as a loadable `galcore.ko` module (`insmod`'d from stock's own `/etc/profile`, not compiled into the kernel image); confirmed working on this project's 4.19.192 kernel via its own `galcore.ko` 6.2.4.p1.8 + a matched `libGAL.so`. Background: [§1.1](HARDWARE_AND_SOC_REFERENCE.md), [§1.5](AUDIO_SUBSYSTEM_INVESTIGATION.md), [§1.7](DISPLAY_SUBSYSTEM.md) |
| USB controller | MUSB (on-SoC, dual-port: `usb0`/`usb1`) | Host/gadget — `usb0` is the board's only externally-facing port (CDC-NCM to host PC at `192.168.7.1`, USB-stick boot, wired Android Auto); `usb1` has no external connector and is host mode purely for the onboard RTL8811CU WiFi chip; port role is boot-command-dependent (see §7.0). Background: [§1.1](HARDWARE_AND_SOC_REFERENCE.md) |
| MMC/SD controller | Synopsys DesignWare `dw-mshc` (MMC0 @ `0xec400000`, MMC1 @ `0xec800000`) | MMC0 = SD card slot, confirmed working (`mmc0: new SD card`); MMC1's DTS comment calls it "SDIO WiFi Controller" but this is confirmed wrong — the real WiFi chip enumerates on USB (`usb1`), not SDIO — MMC1's actual role is unconfirmed. Background: [§1.1](HARDWARE_AND_SOC_REFERENCE.md) |
| UARTs | 6× on-SoC UART (`UART0`–`UART5`) + hsuart pair | UART0 = serial console `/dev/ttyS0` (§2.0); hsuart0 (UART4, `0xe4f00000`) = MCU link `/dev/ttyHS0`; hsuart1 (UART5, `0xe4800000`) = Bluetooth `/dev/ttyHS1`; a second, unexplained port `/dev/ttyS2` (4800 baud) carries real framed traffic to an unidentified peripheral. Background: [§1.3](../archive/MCU_ADAPTERS.md) |
| NAND | Toshiba TC58BVG0S3HTA00, 128 MB SLC | Firmware/rootfs storage, on a soldered daughter module (the "Limcet Box" compute module). Background: [§9.0](../guide/DEVICE_GUIDE.md#90-nand-partition-layout) |
| MCU | STM32F105RBT6 (ARM Cortex-M3) | Vehicle-side I/O — CAN bus, touch/button/reverse/ACC-IGN signals — talks to the ARK1668 over `/dev/ttyHS0`. Background: [§1.3](../archive/MCU_ADAPTERS.md) |
| CAN transceiver | NXP TJA1042 | Bridges the MCU's CAN controller to the vehicle CANH/CANL lines. Background: [§1.2](CANBUS.md) |
| Bluetooth module | Feasycom FSC-BT8251 V1.1 (Realtek RTL8761B / RTL-series BT SoC) | HFP/A2DP/AVRCP/iAP2, over `/dev/ttyHS1` at 1.5Mbps; enable pin `gpio91`. Background: [§1.4](WIRELESS_AND_INIT.md) |
| WiFi chip | Realtek RTL8811CU | Onboard, over USB (`usb1`). Background: [§1.4](WIRELESS_AND_INIT.md) |
| Rear camera decoder | RN6752 | CVBS composite → ITU-656 digital video for the reversing camera feed. Background: [§1.1](HARDWARE_AND_SOC_REFERENCE.md) |
| Audio DAC/ADC | ARK1668 on-SoC sigma-delta DAC (`ark_sddac`) + ADC (`ark_sdadc`), I2S1 @ `0xe4000000` (DAC) / `0xe8200000` (ADC) | The real, confirmed-only playback/capture path (stock's own `aplay -l`: `card 0: ARKSDDAC [ARK-SDDAC]`). A 2026-07-16 theory that playback instead routed through an external Cirrus Logic CS4334 chip was investigated and reverted — `cs4334_*` disassembles to no-op stubs in stock's own kernel, i.e. a vestigial board-file dai-link with no real chip behind it, not a second physical DAC. Background: [§1.5](AUDIO_SUBSYSTEM_INVESTIGATION.md) |
| Audio IC | Rohm BD37033FV | 5.1-ch digital sound processor (volume/mixing/EQ) — **physically present on the real vehicle board**, but driven from the **STM32F105 companion MCU's own I2C1** (`PB6`/`PB7`), not the SoC: the SoC's own I2C pins/buses never get an ACK (`tools/bd37033-test`, no response at `0x40`/`0x41` on `/dev/i2c-0`, `/dev/i2c-1`, or direct bit-bang GPIO 9/121 / GPIO 3/2, any GPIO 34 state) — that's what stock's SoC-side `SoundType=0` bypass reflects. The MCU's own driver is separate and hardware-confirmed: gated by a strap on `PC11`+`PA10`, it fires ~40s after ACC goes active and writes a 19-register init table to the IC over I2C1, with retries and graceful NACK-handling if unpopulated (zero faults either way). Background: [§1.5](AUDIO_SUBSYSTEM_INVESTIGATION.md), [§1.6](BD37033.md) |
| Display adapter | DC_FUJITSU_CON96P_REV_002 (interposer) | Adapts the main board's edge connector to the LCD panel's 96-pin Fujitsu FPC. Background: [§1.7](DISPLAY_SUBSYSTEM.md) |
| LCD Display | 800×480 RGB888 | Part of the factory head unit. Background: [§1.7](DISPLAY_SUBSYSTEM.md) |
| Touchscreen | ARK1668 on-SoC resistive ADC/TSC block (`ark_adc_mmio_base`, phys `0xe4500000`) | SoC ADC node `/dev/input/event0` (`ark1680_ts`) is unused/dormant on this board — vehicle touch panel events are read directly by the STM32F105 MCU and forwarded over `/dev/ttyHS0` (`libMcuCenter.so`). Background: [§1.3](../archive/MCU_ADAPTERS.md), [§1.8](ARK1680_TS_REVERSE_ENGINEERING.md) |

**Connecting to the existing car wiring:**

- A multi-pin harness intercepts the vehicle's existing wiring and routes a subset of it to the Limcet board.
- Steering wheel controls are not believed to be read via an ADC voltage divider on a dedicated SWC wire, despite the `EnableSWCSwitchHardware` option in the ARK1668 config. The STM32F105 MCU instead decodes Toyota-specific messages directly off the vehicle's **CAN bus** (through the TJA1042 transceiver) and forwards translated key events to the ARK1668 over UART. Detailed MCU discrete GPIO pinout and firmware registers: [`docs/archive/MCU_FIRMWARE_DECOMPILATION.md` §7](../archive/MCU_FIRMWARE_DECOMPILATION.md#7-stm32-mcu-discrete-gpio-pinout--hardware-controls).
- The reversing camera connects as a standard CVBS composite feed, decoded by the RN6752 into digital video for the SoC. It's believed that this route is used for early camera loading (with 2s of boot) while the rest of the system is still initialising.
- Microphone input: the external 3.5mm aftermarket jack. The stock UI also offers a factory (roof console) microphone, but on the Prado that toggle never worked: the Prado's MCU firmware has no microphone switching at all. The stock "microphone" setting sends the camera-type ID, and the `GPIOB Pin 6` / `CMD 0xA0 [0x09]` mux comes from the Volvo build; on the Prado, ID `0x09` selects a wired reverse input instead ([`MCU_COMMAND_REFERENCE.md`](../mcu/MCU_COMMAND_REFERENCE.md#prado-mcu-limcet-v10-1302-ground-truth)). Full hardware wiring, `MACC` +5V power requirements, and ALSA capture details: [`docs/reference/AUDIO_SUBSYSTEM_INVESTIGATION.md`](AUDIO_SUBSYSTEM_INVESTIGATION.md#confirmed-microphone-hardware-architecture--analog-input-multiplexer).

### Block diagram by domain

```mermaid
flowchart TD
    subgraph FACTORY["Factory Vehicle Interface -- existing car wiring & head unit"]
        PowerIn["12V Battery / GND"]
        CANBus["Vehicle CAN Bus (CAN H/L)"]
        SWCKeys["Steering Wheel Controls (SWC)<br/>decoded from CAN traffic, not a separate wire"]
        CamFactory["Factory Reversing Camera (CVBS)"]
        LCDPanel["800x480 TFT LCD Panel + Resistive Touchscreen<br/>(factory head unit display)"]
    end

    subgraph MCUD["MCU Domain -- STM32F105 (Vehicle-Facing I/O)"]
        DCDC["DC-DC Converter<br/>+5V / +3V3 / +9V rails"]
        MCUHub["STM32F105 MCU + CAN Trx (TJA1042)"]
    end

    subgraph SOCD["SoC Domain -- ARK1668/ARK1680 (Applications Processor)"]
        ARKBrain["ARK1668/ARK1680 SoC (ARM Cortex-A5)<br/>LCDC - Vivante GPU - Hantro VPU - Audio DAC/ADC"]
        CamDec["Camera Video Decoder<br/>RN6752 CVBS to ITU-656"]
    end

    subgraph PERIPH["On-Board Storage & Wireless"]
        Memory["Storage & Memory<br/>128MB SLC NAND - DDR3 SDRAM"]
        Wireless["Wireless & External I/O<br/>RTL8811CU WiFi (USB1) - FSC-BT8251 BT (ttyHS1) - USB0"]
    end

    subgraph CABIN["Cabin Audio I/O"]
        AudioOut["Cabin Audio Pipeline<br/>BD37033FV DSP (MCU-controlled via I2C1) - Power Amp - Speakers"]
        MicIn["Microphone Input<br/>External 3.5mm jack"]
    end

    %% Factory Vehicle Interface -> whichever domain actually owns each signal
    PowerIn ==>|12V Power Feed| DCDC
    CANBus ==>|CAN Frames| MCUHub
    SWCKeys -.->|Decoded Key Events| MCUHub
    CamFactory --->|CVBS Video| CamDec
    LCDPanel -.->|Resistive Touch Sense| MCUHub

    %% Power distribution
    DCDC ==>|Regulated Rails| ARKBrain
    DCDC ==>|Regulated Rails| MCUHub

    %% The single chokepoint: MCU <-> SoC
    MCUHub <==>|"UART /dev/ttyHS0 38400<br/>Touch XY - CAN/SWC Keys - Reverse Gear - Rotary Knob"| ARKBrain

    %% SoC -> storage/wireless
    ARKBrain <-->|NAND & DDR3 Bus| Memory
    ARKBrain <-->|USB & High-Speed UART| Wireless
    CamDec ==>|ITU-656 Digital Video| ARKBrain

    %% SoC/MCU -> factory display & cabin audio/mic (the physical endpoints both domains drive)
    ARKBrain ==>|RGB888 Video Out| LCDPanel
    ARKBrain --->|"I2S1 Digital Audio -- bypasses BD37033FV, direct to Power Amp"| AudioOut
    MicIn --->|Analog Voice Capture| ARKBrain
    MCUHub -.->|I2C1 PB6/PB7 Register Control| AudioOut

    classDef soc fill:#d4edda,stroke:#28a745,color:#155724
    classDef mcu fill:#cfe2ff,stroke:#0d6efd,color:#052c65
    classDef storage fill:#d1ecf1,stroke:#17a2b8,color:#0c5460
    classDef power fill:#fff3cd,stroke:#e0a800,color:#856404
    classDef factory fill:#f8f9fa,stroke:#6c757d,color:#343a40
    classDef shared fill:#f8f9fa,stroke:#6c757d,color:#343a40

    class ARKBrain,CamDec soc
    class MCUHub mcu
    class Memory,Wireless storage
    class DCDC power
    class PowerIn,CANBus,SWCKeys,CamFactory,LCDPanel factory
    class AudioOut,MicIn shared
```

Full teardown details and board photos are in [`hardware/BOARD_ANALYSIS.md`](../../hardware/BOARD_ANALYSIS.md).
