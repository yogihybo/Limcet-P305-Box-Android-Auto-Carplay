# Documentation

**New here? Read [How it works](HOW_IT_WORKS.md) first**, then the page for the part you care about:
[Startup and storage](system/startup.md) · [Screen and camera](system/screen.md) ·
[Sound](system/sound.md) · [Phone](system/phone.md) · [Car](system/car.md)

Those pages say how things work **now**. For the chips, addresses, protocols, stock software and
what the research concluded, read the **[technical reference](TECHNICAL.md)**.

| Folder | Contents |
|---|---|
| [system/](system/) | How each part works now |
| [guide/](guide/) | How to do something |
| [reference/](reference/), [mcu/](mcu/) | The investigations behind the technical reference. Long, and partly history |
| [archive/](archive/) | Old plans, handoffs, session logs and boot logs. Often superseded, so don't follow them as instructions |

## Guides

| Document | Covers |
|---|---|
| [INSTALL](guide/INSTALL.md) | Putting the `custom_ui` image on a box, first start, SSH, going back to stock |
| [RELEASING](guide/RELEASING.md) | Building images and release packages |
| [DEVICE_GUIDE](guide/DEVICE_GUIDE.md) | Stock firmware and recovery: boot, internal flash, access, serial console |
| [KERNEL_6.18_TEST](guide/KERNEL_6.18_TEST.md) | Testing the new kernel and the open video decoder, in two stages |
| [UBOOT_BUILD_GUIDE](guide/UBOOT_BUILD_GUIDE.md) | Building U-Boot for this board |
| [BUILD_BOOTABLE_IMAGE](guide/BUILD_BOOTABLE_IMAGE.md) | SD image running the *stock* interface |
| [SD_USB_BOOT_REFERENCE](guide/SD_USB_BOOT_REFERENCE.md) | Command sequences for booting the stock kernel from SD/USB |
| [BUILD_FLASH_TOOL](guide/BUILD_FLASH_TOOL.md), [UPDATE_MECHANISMS](guide/UPDATE_MECHANISMS.md) | NAND update packages (**writes internal flash**) |

## Investigations

The evidence behind the [technical reference](TECHNICAL.md), which has the conclusions.

| Area | Documents |
|---|---|
| Hardware | [HARDWARE_AND_SOC_REFERENCE](reference/HARDWARE_AND_SOC_REFERENCE.md), [HARDWARE_ARCHITECTURE](reference/HARDWARE_ARCHITECTURE.md) (diagrams), [board analysis](../hardware/BOARD_ANALYSIS.md), [PARTITION_LAYOUT](reference/PARTITION_LAYOUT.md) |
| Boot and kernel | [UBOOT_REVERSE_ENGINEERING](reference/UBOOT_REVERSE_ENGINEERING.md), [KERNEL_REFERENCE](reference/KERNEL_REFERENCE.md) |
| Display and touch | [DISPLAY_SUBSYSTEM](reference/DISPLAY_SUBSYSTEM.md), [ARK_DISP_STOCK_DECOMPILATION](reference/ARK_DISP_STOCK_DECOMPILATION.md), [ARK1680_TS_REVERSE_ENGINEERING](reference/ARK1680_TS_REVERSE_ENGINEERING.md) |
| Audio | [AUDIO_SUBSYSTEM_INVESTIGATION](reference/AUDIO_SUBSYSTEM_INVESTIGATION.md), [BD37033](reference/BD37033.md) |
| Wi-Fi and Bluetooth | [BLUEZ_AND_KERNEL_BLUETOOTH](reference/BLUEZ_AND_KERNEL_BLUETOOTH.md) (current), [WIRELESS_AND_INIT](reference/WIRELESS_AND_INIT.md), [BLUEWARE_AT_COMMANDS](reference/BLUEWARE_AT_COMMANDS.md) (stock) |
| CAN | [CANBUS](reference/CANBUS.md), [REAR_DVD_CANBUS_INVESTIGATION](reference/REAR_DVD_CANBUS_INVESTIGATION.md) |
| Stock software | [UI_AND_APP_ANALYSIS](reference/UI_AND_APP_ANALYSIS.md), [MSN_APP_ARCHITECTURE](reference/MSN_APP_ARCHITECTURE.md), [SETTINGS_REFERENCE](reference/SETTINGS_REFERENCE.md), [USERDATA_REVIEW](reference/USERDATA_REVIEW.md), [SECURITY_REVIEW](reference/SECURITY_REVIEW.md) |
| Provenance | [SOURCES](reference/SOURCES.md), [VENDOR_SOURCE](reference/VENDOR_SOURCE.md), [VENDOR_BSP_RESEARCH](reference/VENDOR_BSP_RESEARCH.md) |
| `custom_ui` | [README](../custom_ui/README.md), [micro_aap](../custom_ui/micro_aap/README.md) |

## Microcontroller (STM32F105)

This is a separate project from the main image: see [MCU firmware](../hardware/MCU/README.md) for what's what.
A normal `custom_ui` install doesn't touch the microcontroller. **Several of these describe the
Volvo build, not the Prado's**; where they disagree, the "Prado MCU: ground truth" section of the
command reference wins.

| Document | Covers |
|---|---|
| [MCU_COMMAND_REFERENCE](mcu/MCU_COMMAND_REFERENCE.md) | The SoC-to-MCU serial protocol. Start here |
| [MCU_FIRMWARE_VERIFIED_FINDINGS](mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md) | Numbered log of everything verified |
| [MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT](mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md) | Function-by-function breakdown of the factory firmware |
| [Volvo firmware review](../hardware/MCU/other_vehicles/VOLVO_FIRMWARE_REVIEW.md), [clean-room app](../hardware/MCU/source/README.md), [bootloader](../hardware/MCU/bootloader/README.md) | This project's own firmware |
| [SILICON_DUMP_AND_RECONSTRUCTION](mcu/SILICON_DUMP_AND_RECONSTRUCTION.md), [BOOTLOADER_HANG_TRACE](mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md), [SWD guide](mcu/MCU_SWD_DEBUGPROBE_AND_RDP_EXPLOIT_GUIDE.md) | How the factory firmware was read out and rebuilt |
| [MCU_LIVE_UPDATE_FAILSAFE_PLAN](mcu/MCU_LIVE_UPDATE_FAILSAFE_PLAN.md), [LIVE_VEHICLE_FLASH_AND_RECOVERY_PROTOCOL](mcu/LIVE_VEHICLE_FLASH_AND_RECOVERY_PROTOCOL.md) | Read both before flashing a microcontroller in a car |
| [SRAM](mcu/MCU_SRAM_TEST_EXECUTION_PLAN.md), [CAN sniffing](mcu/MCU_CAN_BUS_SWD_SNIFFING_PLAN.md) and [video relay](mcu/MCU_VIDEO_RELAY_SWD_TEST_PLAN.md) test plans | Written up, not yet run |
| [Pin map](mcu/stm32f105_pin_map.html) | Interactive pin map |
