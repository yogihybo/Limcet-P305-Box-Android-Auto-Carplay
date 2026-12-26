#include "uart_protocol.h"
#include "can_driver.h"
#include "tea_crypto.h"
#include "gpio_driver.h"
#include "power_manager.h"

static uint8_t g_rx_state = 0;
static uint8_t g_rx_cmd = 0;
static uint8_t g_rx_len = 0;
static uint8_t g_rx_idx = 0;
static uint8_t g_rx_buf[UART_MAX_PAYLOAD];

static UartPacket g_rx_ring[UART_RX_RING_SIZE];
static volatile uint8_t g_rx_head = 0;
static volatile uint8_t g_rx_tail = 0;

static uint8_t calc_checksum(uint8_t cmd, uint8_t len, const uint8_t *payload) {
    uint32_t sum = (uint32_t)cmd + (uint32_t)len;
    for (uint8_t i = 0; i < len; i++) {
        sum += payload[i];
    }
    return (uint8_t)(~sum & 0xFF);
}

void USART2_IRQHandler(void) {
    uint32_t sr = USART2->SR;
    /* Check RXNE or ORE: read SR followed by DR clears ORE cleanly */
    if (sr & ((1UL << 5) | (1UL << 3))) {
        uint8_t byte = (uint8_t)(USART2->DR & 0xFF);
        
        /* Only process payload byte if RXNE is set (data is valid) */
        if (sr & (1UL << 5)) {
            switch (g_rx_state) {
            case 0: /* Wait for header 0x2E */
                if (byte == UART_HEADER_SIG) {
                    g_rx_state = 1;
                }
                break;
                
            case 1: /* Command byte */
                g_rx_cmd = byte;
                g_rx_state = 2;
                break;
                
            case 2: /* Length byte */
                if (byte <= UART_MAX_PAYLOAD && byte > 0) {
                    g_rx_len = byte;
                    g_rx_idx = 0;
                    g_rx_state = 3;
                } else if (byte == 0) {
                    g_rx_len = 0;
                    g_rx_state = 4; /* Checksum directly */
                } else {
                    g_rx_state = 0; /* Invalid length -> resync */
                }
                break;
                
            case 3: /* Payload bytes */
                g_rx_buf[g_rx_idx++] = byte;
                if (g_rx_idx >= g_rx_len) {
                    g_rx_state = 4;
                }
                break;
                
            case 4: /* Checksum byte */
                if (byte == calc_checksum(g_rx_cmd, g_rx_len, g_rx_buf)) {
                    uint8_t next_head = (g_rx_head + 1) % UART_RX_RING_SIZE;
                    if (next_head != g_rx_tail) {
                        g_rx_ring[g_rx_head].cmd = g_rx_cmd;
                        g_rx_ring[g_rx_head].len = g_rx_len;
                        for (uint8_t i = 0; i < g_rx_len; i++) {
                            g_rx_ring[g_rx_head].payload[i] = g_rx_buf[i];
                        }
                        g_rx_head = next_head;
                    }
                }
                g_rx_state = 0;
                break;
                
            default:
                g_rx_state = 0;
                break;
        }
        }
    }
}

void uart_protocol_init(uint32_t baudrate) {
    g_rx_head = 0;
    g_rx_tail = 0;
    g_rx_state = 0;
    
    /* Enable Clocks: USART2, GPIOA */
    RCC->APB1ENR |= (1UL << 17); /* USART2EN */
    RCC->APB2ENR |= (1UL << 2);  /* IOPAEN */
    
    /* USART2 Pins: PA2 TX, PA3 RX */
    /* PA2: Alternate Function Push-Pull 50MHz (Mode 11, CNF 10 -> 0x0B) */
    GPIOA->CRL &= ~(0x0FUL << 8);
    GPIOA->CRL |=  (0x0BUL << 8);
    
    /* PA3: Input Floating / Pull-Up (Mode 00, CNF 01 / 10 -> 0x08) */
    GPIOA->CRL &= ~(0x0FUL << 12);
    GPIOA->CRL |=  (0x08UL << 12);
    GPIOA->ODR |=  (1UL << 3);
    
    /* Configure Baud Rate: adapt dynamically to system clock (HSI 8 MHz vs PLL 72 MHz) */
    uint32_t sws = (RCC->CFGR >> 2) & 3UL;
    if (sws == 0) {
        /* HSI 8 MHz clock: PCLK1 = 8 MHz (bench board without external 25MHz crystal) */
        /* 8000000 / (16 * 38400) = 13.0208 -> Mantissa = 13 (0x0D), Fraction = 0 -> BRR = 0x00D0 */
        if (baudrate == 38400) {
            USART2->BRR = 0x00D0;
        } else {
            USART2->BRR = (8000000 + (baudrate / 2)) / baudrate;
        }
    } else {
        /* PLL 72 MHz clock: PCLK1 = 36 MHz (vehicle board with 25MHz crystal) */
        /* 36000000 / (16 * 38400) = 58.59375 -> Mantissa = 58 (0x3A), Fraction = 10 (0x0A) -> BRR = 0x03AA */
        if (baudrate == 38400) {
            USART2->BRR = 0x03AA;
        } else {
            uint32_t pclk1 = 36000000;
            USART2->BRR = (pclk1 + (baudrate / 2)) / baudrate;
        }
    }
    
    /* Enable Transmitter, Receiver, and RXNE Interrupt */
    USART2->CR1 = (1UL << 13) | (1UL << 5) | (1UL << 3) | (1UL << 2); /* UE, RXNEIE, TE, RE */
    
    /* Enable NVIC IRQ 38 (USART2) */
    nvic_enable_irq(38);
}

void uart_send_byte(uint8_t byte) {
    while ((USART2->SR & (1UL << 7)) == 0) {} /* Wait for TXE */
    USART2->DR = byte;
}

void uart_send_packet(uint8_t cmd, const uint8_t *payload, uint8_t len) {
    uart_send_byte(UART_HEADER_SIG);
    uart_send_byte(cmd);
    uart_send_byte(len);
    for (uint8_t i = 0; i < len; i++) {
        uart_send_byte(payload[i]);
    }
    uart_send_byte(calc_checksum(cmd, len, payload));
}

void uart_send_key_event(uint8_t key_code, uint8_t state) {
    uint8_t payload[2];
    payload[0] = key_code;
    payload[1] = state;
    uart_send_packet(MCU_CMD_INPUT_EVENT, payload, 2);
}

void uart_send_touch_coordinates(uint16_t x, uint16_t y, uint8_t state) {
    /* 5-byte payload matching OEM disassembly 0x08006A98:
     * payload[0] = X & 0xFF
     * payload[1] = X >> 8
     * payload[2] = Y & 0xFF
     * payload[3] = Y >> 8
     * payload[4] = state (0=release, 1=press)
     */
    uint8_t payload[5];
    payload[0] = (uint8_t)(x & 0xFF);
    payload[1] = (uint8_t)((x >> 8) & 0xFF);
    payload[2] = (uint8_t)(y & 0xFF);
    payload[3] = (uint8_t)((y >> 8) & 0xFF);
    payload[4] = state;
    uart_send_packet(MCU_CMD_STATUS_QUERY, payload, 5);
}

static uint8_t g_vehicle_status_byte = MCU_STATUS_BASE_FLAGS; /* 0x11 resting state */

/* CMD 0xA0 settings mirror of the factory's 0x200001BC struct (handler below). */
static McuSettings g_settings;

void uart_send_reverse_state(bool reverse_active) {
    /* Prado factory (0x080066D4): the reverse bit is only reported while
     * the camera mode (CMD 0xA0 ID 0x00) is 0, aftermarket camera. */
    if (reverse_active && g_settings.mode_3b == 0) {
        g_vehicle_status_byte |= MCU_STATUS_BIT_REVERSE; /* Bit 2 -> 0x15 (reversing) */
    } else {
        g_vehicle_status_byte &= ~MCU_STATUS_BIT_REVERSE; /* Clear Bit 2 -> 0x11 */
    }
    uint8_t payload[6] = { g_vehicle_status_byte, 0x00, 0x00, 0x00, 0x00, 0x00 };
    uart_send_packet(MCU_CMD_ILLUMINATION_STATUS, payload, 6);
}

void uart_send_headlights_state(bool lights_on) {
    if (lights_on) {
        g_vehicle_status_byte |= MCU_STATUS_BIT_ILLUM; /* Bit 1 -> 0x13 (headlights ON) */
    } else {
        g_vehicle_status_byte &= ~MCU_STATUS_BIT_ILLUM; /* Clear Bit 1 -> 0x11 */
    }
    uint8_t payload[6] = { g_vehicle_status_byte, 0x00, 0x00, 0x00, 0x00, 0x00 };
    uart_send_packet(MCU_CMD_ILLUMINATION_STATUS, payload, 6);
}

void uart_send_lcd_source(uint8_t mode) {
    uint8_t payload[3] = { mode, 0x04, 0x00 };
    uart_send_packet(MCU_CMD_LCD_SOURCE_REPORT, payload, 3);
}

/* CMD 0x30 [sub-type, value]: the factory's sender is 0x08006908. */
void uart_send_dip_report(uint8_t subtype, uint8_t value) {
    uint8_t payload[2] = { subtype, value };
    uart_send_packet(MCU_CMD_DISPLAY_PROFILE, payload, 2);
}

void uart_send_version_report(void) {
    /* Exactly as the factory app sends it: CMD 0x7F, 16 bytes, no padding
     * (bench capture, MCU_FIRMWARE_VERIFIED_FINDINGS.md section 40). */
    static const uint8_t kMcuVersion[16] = { 'L','i','m','c','e','t','-','V','1','.','0','-','1','3','0','2' };
    uart_send_packet(MCU_CMD_VERSION_REPORT, kMcuVersion, sizeof kMcuVersion);
}

void uart_trigger_bootloader_reset(void) {
    /* Set bootloader update magic in RAM */
    *BOOTLOADER_MAGIC_ADDR = BOOTLOADER_MAGIC_VAL;
    
    /* Disable interrupts and spin to let IWDG / Software Reset fire */
    __asm__ volatile("cpsid i");
    SCB->AIRCR = (0x5FAUL << 16) | (1UL << 2); /* SYSRESETREQ */
    while (1) {}
}

/* Inbound Command Handlers */
static void handle_init_handshake(const UartPacket *p) {
    (void)p;
    /* On init handshake (CMD 0x81), broadcast current vehicle status, LCD source, and version */
    uint8_t status_payload[6] = { g_vehicle_status_byte, 0x00, 0x00, 0x00, 0x00, 0x00 };
    uart_send_packet(MCU_CMD_ILLUMINATION_STATUS, status_payload, 6);

    uint8_t lcd_payload[3] = { MCU_LCD_SOURCE_AFTERMARKET, 0x04, 0x00 };
    uart_send_packet(MCU_CMD_LCD_SOURCE_REPORT, lcd_payload, 3);

    uart_send_version_report();

    /* The factory's CMD 0x81 reply also carries CMD 0x30 [0x00, variant]
     * (bench capture: 2E 30 02 00 03 ..). */
    uart_send_dip_report(MCU_DIP_REPORT_VARIANT, gpio_get_board_variant());
}

/* 0x82: App mode change (e.g. CarPlay/Android Auto active vs OEM head unit
 * active). CORRECTED (2026-09-14): an earlier version of this handler drove
 * GPIOB->BSRR/BRR on pins 0 and 6 directly ("TOUCH_SEL"/"MIC_SEL" relays).
 * That was never actually in the real firmware -- direct disassembly of the
 * real handler (0x08008bd4, docs/mcu/MCU_COMMAND_REFERENCE.md's "CMD 0x82 real
 * MCU-side trace") shows it only writes an internal struct (0x20000282:
 * payload[0]==1 -> {1,4}, else -> {2,1}) that feeds a CAN-bus mode-
 * announcement / MCU->SoC status message -- it never drives any GPIO
 * output. GPIOB Pin 0 (TOUCH_SEL) is driven entirely autonomously elsewhere
 * (touch_driver.c's touch_process_digitizer(), based on real PA0/PC4
 * sensing), and GPIOB Pin 6 was never a real output at all -- see
 * gpio_driver.h's GPIO_PIN_MIC_SENSE comment and
 * docs/mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md section 28. Reimplemented here
 * to match: track the mode locally (so mcu_settings_get()-style future
 * consumers have it available) with no direct hardware side effect,
 * consistent with what the real firmware actually does. */
static uint8_t g_app_mode = 0;

static void handle_app_state(const UartPacket *p) {
    if (p->len < 1) {
        return;
    }
    uint8_t mode = p->payload[0];
    if (mode == 0 && p->len >= 3 && p->payload[2] != 0) {
        mode = p->payload[2];
    }
    g_app_mode = mode;
}

/* Factory CMD 0x82 handler (0x080065D8): payload[0] == 1 -> mode 1 ("aftermarket",
 * touch polled), anything else -> mode 2. 0 until the SoC has sent CMD 0x82. */
uint8_t uart_get_app_mode(void) {
    if (g_app_mode == 0) {
        return 0;
    }
    return (g_app_mode == 1) ? 1 : 2;
}

/* 0x84: Audio Route. Real firmware (0x08008808) is NOT a simple PA1 mute
 * toggle -- that was never independently disassembly-confirmed (its
 * originally-cited address, 0x0800599C, was already proven wrong for a
 * closely related claim -- see MCU_FIRMWARE_VERIFIED_FINDINGS.md). The real
 * handler:
 *   - Masks the incoming value to 4 bits (0-15), ignores it entirely if >=6.
 *   - Stores it into a debounced/shadowed state field (separate SRAM struct,
 *     base 0x20000238 -- NOT the same struct CMD 0xA0 uses, base 0x200001D8).
 *   - On a real change, value==0 sends the literal ASCII string
 *     "AT+AUDROUTE=1\r\n" over USART3 (same channel as CMD 0x87's Bluetooth
 *     relay and id=0x00's "AT+UPGRADE" command), then calls the shared relay
 *     dispatcher above with state=0 -- but ONLY if this handler's own gate
 *     byte (struct offset 0x5e IN THIS STRUCT) == 0.
 *   - value==3 sends "AT+AUDROUTE=2\r\n", dispatcher state=1, same gate.
 *   - value==1/2/4/5: state stored, no further action (matches the real
 *     firmware's own no-op there).
 * Real, notable, unresolved finding: this handler's gate condition
 * ("proceed if ==0") is the OPPOSITE polarity of CMD 0xA0 id=0x11's own gate
 * ("proceed if ==1") -- and it's genuinely unclear whether these are the
 * same underlying flag at two different relative offsets into overlapping
 * SRAM structs, or two independent flags. Implemented here as a SEPARATE
 * local state field (not reusing McuSettings.flag_5e) to avoid conflating
 * two real values this session couldn't confirm are the same variable. */
/* (CMD 0x84 audio-route state removed: not a Prado command, section 44.) */


/* handle_diag_read_mem() (CMD 0x90) REMOVED 2026-08-30 -- see the
 * dispatch table's own comment below for the full explanation. This was
 * a fictional arbitrary-memory-read handler ([Addr_B3,B2,B1,B0,Length]
 * -> raw pointer dereference -> echo bytes back), disproven by direct
 * disassembly of this device's own can_app.bin plus 4 other real
 * DCn32-family firmware variants -- none of them have it. */

/* USART3 / Bluetooth AT-command relay (CMD 0x87). Real pins confirmed via
 * disassembly this session (see uart_protocol.h's SOC_CMD_BT_AT_RELAY comment):
 * PB10 = TX (AF push-pull), PB11 = RX (input floating/pull-up). Baud is an
 * unconfirmed best-guess (9600), matching common BT-module AT-mode defaults. */
static bool g_usart3_initialized = false;

void usart3_relay_init(void) {
    if (g_usart3_initialized) {
        return;
    }

    RCC->APB1ENR |= (1UL << 18); /* USART3EN */
    RCC->APB2ENR |= (1UL << 3);  /* IOPBEN */

    /* PB10: Alternate Function Push-Pull 50MHz (Mode 11, CNF 10 -> 0x0B) */
    GPIOB->CRH &= ~(0x0FUL << 8);
    GPIOB->CRH |=  (0x0BUL << 8);

    /* PB11: Input Floating / Pull-Up (Mode 00, CNF 10 -> 0x08) */
    GPIOB->CRH &= ~(0x0FUL << 12);
    GPIOB->CRH |=  (0x08UL << 12);
    GPIOB->ODR |=  (1UL << 11);

    /* 36 MHz / 9600 = 3750 -> Mantissa = 234 (0xEA), Fraction = 6 -> 0xEA6 */
    USART3->BRR = 0x00000EA6;

    USART3->CR1 = (1UL << 13) | (1UL << 5) | (1UL << 3) | (1UL << 2); /* UE, RXNEIE, TE, RE */
    nvic_enable_irq(39);

    g_usart3_initialized = true;
}

void usart3_relay_send(const uint8_t *data, uint8_t len) {
    /* Not a feature of this unit: the Prado's Limcet factory app contains no AT
     * command strings at all and never enables USART3; PB10/PB11 are its I2C2
     * (MCU_FIRMWARE_VERIFIED_FINDINGS.md section 42). The AT+AUDROUTE /
     * AT+UPGRADE / BT-AT relay came from the DCn32 (Volvo) image, and these
     * features never worked on the Prado in earlier testing. Kept as a no-op so
     * the command handlers stay harmless. */
    (void)data;
    (void)len;
}

/* Bluetooth module responses come back asynchronously over USART3 RX; relay them
 * to the SoC as further SOC_CMD_BT_AT_RELAY-tagged outbound packets. This mirrors
 * the "relay" concept but the exact reply framing back to the SoC is NOT
 * independently confirmed from disassembly -- flagged, not asserted as verified. */
static uint8_t g_usart3_rx_buf[UART_MAX_PAYLOAD];
static uint8_t g_usart3_rx_idx = 0;

void USART3_IRQHandler(void) {
    uint32_t sr = USART3->SR;
    if (sr & ((1UL << 5) | (1UL << 3))) { /* RXNE or ORE */
        uint8_t byte = (uint8_t)(USART3->DR & 0xFF);
        if (sr & (1UL << 5)) {
            if (g_usart3_rx_idx < UART_MAX_PAYLOAD) {
                g_usart3_rx_buf[g_usart3_rx_idx++] = byte;
            }
            if (byte == '\n' || g_usart3_rx_idx >= UART_MAX_PAYLOAD) {
                uart_send_packet(SOC_CMD_BT_AT_RELAY, g_usart3_rx_buf, g_usart3_rx_idx);
                g_usart3_rx_idx = 0;
            }
        }
    }
}


/* 0x88: TEA-cipher anti-clone challenge/response. Real algorithm AND real key
 * confirmed via disassembly (see tea_crypto.h/.c for the full derivation,
 * including the real firmware's .data init-table trace that located the key
 * bytes in flash). */


const McuSettings *mcu_settings_get(void) {
    return &g_settings;
}

/* 0xA0: UI settings sync. Real firmware format: [settingId, value] -- see
 * docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md for the full decoded 18-entry TBB jump
 * table this switch mirrors (settingId 0x00-0x11). Handlers with a confirmed
 * physical pin actually drive it; the rest only update the settings struct so
 * a future custom_ui build that queries mcu_settings_get() stays forward-compatible
 * once the remaining pins/subsystems are traced. */
static void handle_sync_settings(const UartPacket *p) {
    if (p->len < 2) {
        return;
    }
    uint8_t setting_id = p->payload[0];
    uint8_t value = p->payload[1];

    switch (setting_id) {
        case 0x00: /* Camera type. Prado factory 0x08006486: value 1 -> mode 1
                    * (factory/OEM camera), 2 -> mode 2, anything else -> 0
                    * (aftermarket). The mode gates the CMD 0x01 reverse bit
                    * (uart_send_reverse_state()) and, in the factory, the
                    * reverse relay logic in Task 5 (0x0800700C). The earlier
                    * AT+UPGRADE-on-2 / mode-3 behaviour came from the DCn32
                    * (Volvo) image; the Prado app has no AT strings at all
                    * (MCU_FIRMWARE_VERIFIED_FINDINGS.md section 51). */
            g_settings.mode_3b = (value == 1 || value == 2) ? value : 0;
            break;

        case 0x01: case 0x02: case 0x03: case 0x04: case 0x05: case 0x06:
        case 0x0e: /* real firmware: shared/no-op target -- genuinely unimplemented there too */
            break;

        case 0x07:
            g_settings.flag_3a = value;
            break;

        case 0x08:
            g_settings.flag_39 = value;
            break;

        case 0x09: /* Prado: 1 = reverse comes from the PB9 wire and the CAN reverse
                    * handlers stand down. Not implemented: CAN reverse always counts here. */
            g_settings.mic_mux_38 = value;
            break;

        case 0x0a:
            g_settings.value_3c = (value < 10) ? value : 9;
            break;

        case 0x0b: /* coordinated 3-pin enable when cleared to 0 (real finding) */
            g_settings.group_3d = value;
            if (value == 0) {
                GPIOA->BSRR = (1UL << 15);
                GPIOB->BSRR = (1UL << 8);   /* PB9 dropped: a floating input in the factory */
            } else {
                GPIOA->BRR = (1UL << 15);
                GPIOB->BRR = (1UL << 8);
            }
            break;

        case 0x0c:
            g_settings.value_40 = value;
            break;

        case 0x0d:
            g_settings.flag_42 = value;
            break;

        case 0x0f: /* real firmware (0x08008B46): plain store to struct offset 0x43,
                    * no GPIO effect at all -- corrects an earlier, wrong "feeds a
                    * PA15 threshold compare" guess; re-traced precisely this session */
            g_settings.value_43 = value;
            break;

        case 0x10: /* real firmware (0x08008B52): plain store to offset 0x44, same
                    * correction as 0x0f -- no GPIO effect */
            g_settings.value_44 = value;
            break;

        case 0x11: /* Microphone source in the stock UI. The Prado factory's
                    * jump table (0x08006470) covers IDs 0x00-0x10 only, so
                    * 0x11 is ignored there -- which is why the factory
                    * microphone toggle never worked. The relay dispatch that
                    * used to run here came from the DCn32 (Volvo) image and
                    * would toggle PC13/PC2 on every reverse change, since
                    * custom_ui sends this ID then. Ignored, as on the Prado. */
            break;

        default: /* 0x01-0x06, 0x0E and >= 0x11 are ignored by the Prado factory too */
            break;
    }
}

static void handle_reboot_bootloader(const UartPacket *p) {
    (void)p;
    /* 0xE1: Enter resident bootloader for YMODEM upgrade */
    uart_trigger_bootloader_reset();
}

/* 0x85: App Protocol response/ACK. Real firmware (0x08008BA8) stores 3
 * payload bytes into persistent state, then queues an outbound packet via
 * an indexed lookup into an 81-byte-stride descriptor table (0x80062FC,
 * index=3, length=5) -- that table was NOT mapped this pass, so the exact
 * real ACK byte content isn't reproduced here. Real, confirmed part
 * (storing the 3 bytes) is implemented; the ACK below is a reasonable
 * protocol-consistent approximation (echo the command back), not a
 * byte-exact match to real hardware. */


/* 0xFF: System State Reset. Real firmware (0x080088E8) is a sub-command
 * dispatch on payload[0] (values 0-9 are genuinely no-op there too; only
 * sub-id 0x7F triggers real action -- the same indexed-table queue call as
 * CMD 0x85 above, index=0, length=0xC). Matches that real dispatch shape:
 * only sub-id 0x7F does anything here, not every 0xFF frame. The real
 * action (per the doc's "clears CAN buffers" description, plausible but
 * not byte-verified against the queued packet content) is approximated as
 * resetting the CAN RX ring -- a real, safe, self-contained effect, not a
 * byte-exact reproduction of the real queued response. */
static void handle_system_reset(const UartPacket *p) {
    if (p->len < 1 || p->payload[0] != 0x7F) {
        return;
    }
    /* Sub-ID 0x7F resets CAN rx ring/buffers. Real firmware returns no UART ACK frame. */
    can_reset_rx_ring();
}

/* Exactly the Prado factory app's SoC command table (0x0800B98C: 0x81, 0x82,
 * 0xA0, 0xFF, 0xE1; MCU_FIRMWARE_VERIFIED_FINDINGS.md section 44). CMD 0x84
 * (audio route), 0x85, 0x87 (BT AT relay) and 0x88 (TEA challenge) are DCn32
 * (Volvo) commands the Prado MCU ignores -- captures on the car show it never
 * answers 0x88 -- so they are not dispatched; custom_ui's start-up 0x84 is
 * ignored here exactly as the factory ignores it. */
static const UartCmdDispatchEntry g_uart_cmd_table[] = {
    { SOC_CMD_INIT_HANDSHAKE,  {0}, handle_init_handshake },
    { SOC_CMD_APP_STATE,       {0}, handle_app_state },
    { SOC_CMD_SYNC_SETTINGS,   {0}, handle_sync_settings },
    { SOC_CMD_REBOOT_BOOTLDR,  {0}, handle_reboot_bootloader },
    { SOC_CMD_SYSTEM_RESET,    {0}, handle_system_reset }
    /* SOC_CMD_DIAG_READ_MEM (0x90) REMOVED 2026-08-30 -- disproven, not
     * just unconfirmed. Directly read the real 9-entry (cmd,handler_ptr)
     * dispatch table + its exact bounding loop (cmp r4,#9) out of this
     * device's own can_app.bin, AND cross-checked against 4 other real
     * DCn32-family firmware variants (2 more Toyota/generic builds byte-
     * identical to this device's own, 1 Acura build with a genuinely
     * different 7-entry table missing 0x84/0x87 too) -- 0x90 appears in
     * NONE of them. This command never existed; it was a clean-room
     * fabrication (likely inherited from this source's original,
     * "largely unverified handoff document" per this file's own header)
     * that read arbitrary [address,length] and echoed the bytes back --
     * a real, working RDP-bypass/full-flash-dump primitive, had it been
     * real. See docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md's "CMD 0x90 --
     * disproven" section for the full multi-firmware trace. */
};
#define UART_CMD_COUNT (sizeof(g_uart_cmd_table) / sizeof(g_uart_cmd_table[0]))

void uart_process_rx(void) {
    while (g_rx_head != g_rx_tail) {
        UartPacket p = g_rx_ring[g_rx_tail];
        g_rx_tail = (g_rx_tail + 1) % UART_RX_RING_SIZE;
        
        for (uint8_t i = 0; i < UART_CMD_COUNT; i++) {
            if (g_uart_cmd_table[i].cmd == p.cmd && g_uart_cmd_table[i].handler) {
                g_uart_cmd_table[i].handler(&p);
                break;
            }
        }
    }
}
