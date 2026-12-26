/* Runs the FACTORY app's own CAN handlers and ours on the same frames and compares
 * the bytes sent to Linux. Built for ARM and run with qemu-arm: "make test-factory".
 *
 * argv: combined_factory image, SRAM snapshot of that app running on the bench.
 * Hooked in the factory code: the event queue (0x08007764), emptied here after each
 * frame, and the UART send routine (0x0800823A).
 * CMD 0x12, which the factory adds after most 0x01s, isn't part of CAN decoding and
 * is left out. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "uart_protocol.h"
#include "vehicle_profiles.h"

#define FLASH 0x08000000u
#define SRAM  0x20000000u
#define RING  0x20000270u
#define FLAGS 0x200001BCu
#define B(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define W(a)  (*(volatile uint32_t *)(uintptr_t)(a))

static uint8_t out[2][256];
static int len[2];

static void put(int who, const uint8_t *p, int n) {
    if (p[1] == MCU_CMD_LCD_SOURCE_REPORT) return;
    if (len[who] + n > 256) { puts("too much output"); exit(2); }
    memcpy(out[who] + len[who], p, (size_t)n);
    len[who] += n;
}

static void factory_uart(const uint8_t *p, uint32_t n) { put(0, p, (int)n); }
/* The factory's handlers queue events; its main loop sends them afterwards. */
static uint32_t events[16][2];
static int n_events;
static void factory_event(uint32_t queue, uint32_t event, uint32_t arg) {
    if (queue != 0 || event > 10 || n_events == 16) return;
    events[n_events][0] = event;
    events[n_events++][1] = arg;
}
static void factory_send_events(void) {
    for (int i = 0; i < n_events; i++)
        ((void (*)(uint32_t))(uintptr_t)W(0x0800B9B4 + 4 * events[i][0]))(events[i][1]);
    n_events = 0;
}
/* ldr r12,[pc]; bx r12; .word target -- needs a 4-byte boundary, so pad if not on one. */
static void hook(uint32_t at, void *fn) {
    uint16_t *p = (uint16_t *)(uintptr_t)at;
    int pad = (at & 2) != 0;
    if (pad) *p++ = 0xBF00;
    p[0] = 0xF8DF; p[1] = 0xC004; p[2] = 0x4760; p[3] = 0xBF00;
    uint32_t v = (uint32_t)(uintptr_t)fn;
    memcpy(p + 4, &v, 4);
}

void uart_send_packet(uint8_t cmd, const uint8_t *payload, uint8_t n) {
    uint8_t f[40] = { UART_HEADER_SIG, cmd, n };
    uint8_t sum = (uint8_t)(cmd + n);
    for (int i = 0; i < n; i++) { f[3 + i] = payload[i]; sum = (uint8_t)(sum + payload[i]); }
    f[3 + n] = (uint8_t)~sum;
    put(1, f, n + 4);
}
/* As in uart_protocol.c, camera mode 0. */
static uint8_t status = MCU_STATUS_BASE_FLAGS;
static void send_status(uint8_t bit, bool on) {
    status = on ? (status | bit) : (status & (uint8_t)~bit);
    uint8_t p[6] = { status, 0, 0, 0, 0, 0 };
    uart_send_packet(MCU_CMD_ILLUMINATION_STATUS, p, 6);
}
void uart_send_reverse_state(bool on) { send_status(MCU_STATUS_BIT_REVERSE, on); }
void uart_send_headlights_state(bool on) { send_status(MCU_STATUS_BIT_ILLUM, on); }

static void load(const char *path, uint32_t at, uint32_t size) {
    void *m = mmap((void *)(uintptr_t)at, size, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    FILE *f = fopen(path, "rb");
    if (m == MAP_FAILED || !f || fread(m, 1, size, f) != size) { perror(path); exit(2); }
    fclose(f);
}

static uint32_t factory_handler(uint32_t id) {
    /* Entries 2 and 5 hold guessed IDs in the image; use the handlers' addresses. */
    switch (id) {
        case 0x396: return 0x080093D9; case 0x025: return 0x080091E1;
        case 0x614: return 0x0800956B; case 0x1D0: return 0x080092B7;
        case 0x622: return 0x080095E5; default:    return 0x0800962D;
    }
}

static void show(const char *who, const uint8_t *p, int n) {
    printf("  %s", who);
    for (int i = 0; i < n; i++) printf(" %02X", p[i]);
    puts("");
}

int main(int argc, char **argv) {
    static const uint32_t ids[] = { 0x396, 0x025, 0x614, 0x1D0, 0x622, 0x127 };
    static const uint8_t gears[] = { 0x02, 0x02, 0x02, 0x09, 0x0C, 0x10, 0x82, 0x00 };
    int seen[6] = { 0 }, sent[6] = { 0 }, frames = 300000;
    if (argc != 3) return 2;
    load(argv[1], FLASH, 0x10000);
    load(argv[2], SRAM, 0x10000);
    hook(0x08007764, (void *)factory_event);
    hook(0x0800823A, (void *)factory_uart);
    __builtin___clear_cache((char *)FLASH, (char *)FLASH + 0x10000);
    vehicle_profiles_init();
    srand(1);

    for (int n = 0; n < frames; n++) {
        CanFrame f;
        uint8_t entries;
        const CanDispatchEntry *t = vehicle_get_dispatch_table(1, &entries);
        int k = rand() % 6;
        memset(&f, 0, sizeof f);
        f.id = ids[k];
        f.dlc = 8;
        for (int i = 0; i < 8; i++) f.data[i] = (uint8_t)(rand() >> 7);
        if (f.id == 0x1D0 && rand() % 8) f.data[2] = gears[rand() % 8];
        if (f.id == 0x127 && rand() % 4) f.data[5] = (uint8_t)(0x10 | (f.data[5] & 0x0F));
        if (f.id == 0x025 && rand() % 2) f.data[0] = (rand() & 1) ? 0x0F : 0x00;

        len[0] = len[1] = 0;
        B(RING + 0x12D) = 0;
        memset((void *)RING, 0, 20);
        W(RING) = f.id;
        B(RING + 10) = 8;
        memcpy((void *)(RING + 11), f.data, 8);
        ((void (*)(void))(uintptr_t)factory_handler(f.id))();
        factory_send_events();
        for (int i = 0; i < entries; i++)
            if (t[i].can_id == f.id) t[i].handler(&f);

        uint8_t turn = (uint8_t)(B(FLAGS + 10) | B(FLAGS + 9) << 1 | B(FLAGS + 11) << 2);
        bool same = len[0] == len[1] && !memcmp(out[0], out[1], (size_t)len[0]) &&
                    turn == g_vehicle_indicators &&
                    (f.id != 0x1D0 || B(FLAGS + 0x13) == g_vehicle_gear);
        seen[k]++;
        if (len[0]) sent[k]++;
        if (!same) {
            printf("DIFFERENT at frame %d, ID 0x%03X\n", n, (unsigned)f.id);
            show("data   ", f.data, 8);
            show("factory", out[0], len[0]);
            show("ours   ", out[1], len[1]);
            printf("  gear %u / %u, indicators %u / %u\n", B(FLAGS + 0x13), g_vehicle_gear, turn, g_vehicle_indicators);
            return 1;
        }
    }
    for (int k = 0; k < 6; k++)
        printf("  0x%03X: %d frames the same, %d of them sent something\n", (unsigned)ids[k], seen[k], sent[k]);
    printf("Factory comparison: all %d frames gave the same result\n", frames);
    return 0;
}
