/* Runs the FACTORY app's picture switching, HOME button, ignition, reverse wire and
 * settings code beside ours, on random sequences, and compares every output pin and
 * every byte sent to Linux. Part of "make test-factory", run with qemu-arm.
 *
 * argv: combined_factory image, SRAM snapshot of that app running on the bench.
 * Frames sent in one step are compared in any order.
 *
 * Two halfwords of the factory routine (0x08007222, 0x08007224) were never read from
 * the chip. The image has "mode is 2" there, which fits the Volvo version; a reading
 * from the car must confirm it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "stm32f105.h"
#include "gpio_driver.h"
#include "screen_switch.h"
#include "uart_protocol.h"
#include "vehicle_profiles.h"

#define FLAGS 0x200001BCu
#define RX    0x20000210u
#define RING  0x20000270u
#define MODE  0x2000025Au
#define B(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define H(a)  (*(volatile uint16_t *)(uintptr_t)(a))
#define W(a)  (*(volatile uint32_t *)(uintptr_t)(a))
#define CALL(a, x) ((void (*)(uint32_t))(uintptr_t)(a))(x)

static uint8_t frames[2][16][24];
static int count[2];
static uint8_t pins[2][7];
static uint32_t now_ms;
static bool ignition, wire_reverse;

static void put(int who, const uint8_t *p, uint32_t n) {
    if (count[who] == 16 || n > 24) { puts("too much output"); exit(2); }
    memset(frames[who][count[who]], 0, 24);
    memcpy(frames[who][count[who]++], p, n);
}

/* The factory's side. */
static uint32_t events[32][2];
static int n_events;
static void add_event(uint32_t event, uint32_t arg, bool front) {
    if (n_events == 32) exit(2);
    if (front) memmove(events[1], events[0], sizeof events[0] * (size_t)n_events);
    int at = front ? 0 : n_events;
    events[at][0] = event;
    events[at][1] = arg;
    n_events++;
}
static void f_event(uint32_t q, uint32_t e, uint32_t a) { if (q == 0) add_event(e, a, false); }
static void f_front(uint32_t q, uint32_t e, uint32_t a) { if (q == 0) add_event(e, a, true); }
static void f_uart(const uint8_t *p, uint32_t n) { put(0, p, n); }
static void f_pc12(uint32_t v) { pins[0][SCREEN_PIN_PC12] = v != 0; }
static void f_pb8(uint32_t v)  { pins[0][SCREEN_PIN_PB8]  = v != 0; }
static void f_pb2(uint32_t v)  { pins[0][SCREEN_PIN_PB2]  = v != 0; }
static void f_pc13(uint32_t v) { pins[0][SCREEN_PIN_PC13] = v != 0; }
static void f_pc15(uint32_t v) { pins[0][SCREEN_PIN_PC15] = v != 0; }
static void f_pc10(uint32_t v) { pins[0][SCREEN_PIN_PC10] = v != 0; }
static void f_pa15(uint32_t v) { pins[0][SCREEN_PIN_PA15] = v != 0; }

static void hook(uint32_t at, void *fn) {
    uint16_t *p = (uint16_t *)(uintptr_t)at;
    if (at & 2) *p++ = 0xBF00;
    p[0] = 0xF8DF; p[1] = 0xC004; p[2] = 0x4760; p[3] = 0xBF00;
    uint32_t v = (uint32_t)(uintptr_t)fn;
    memcpy(p + 4, &v, 4);
}
static void send_events(void) {
    while (n_events) {
        uint32_t e = events[0][0], a = events[0][1];
        memmove(events[0], events[1], sizeof events[0] * (size_t)--n_events);
        if (e < 12) CALL(W(0x0800B9B4 + 4 * e), a);
    }
}

/* Ours. */
uint32_t system_millis(void) { return now_ms; }
void uart_send_packet(uint8_t cmd, const uint8_t *payload, uint8_t n) {
    uint8_t f[40] = { UART_HEADER_SIG, cmd, n };
    uint8_t sum = (uint8_t)(cmd + n);
    for (int i = 0; i < n; i++) { f[3 + i] = payload[i]; sum = (uint8_t)(sum + payload[i]); }
    f[3 + n] = (uint8_t)~sum;
    put(1, f, n + 4u);
}
void gpio_screen_pin(screen_pin_t pin, bool high) { pins[1][pin] = high; }
bool gpio_get_acc_status(void) { return ignition; }
bool gpio_get_reverse_wire(void) { return wire_reverse; }
uint8_t gpio_get_board_variant(void) { return B(FLAGS + 0x36); }
void can_reset_rx_ring(void) {}

static void map(const char *path, uint32_t at, uint32_t size) {
    void *m = mmap((void *)(uintptr_t)at, size, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    if (m == MAP_FAILED) { perror("mmap"); exit(2); }
    if (!path) return;
    FILE *f = fopen(path, "rb");
    if (!f || fread(m, 1, size, f) != size) { perror(path); exit(2); }
    fclose(f);
}

extern void USART2_IRQHandler(void);

static void set_lines(void) {
    GPIOD->IDR = ignition ? 0 : 1u << 2;        /* both inputs are active low */
    GPIOB->IDR = wire_reverse ? 0 : 1u << 9;
}

/* A command from Linux: into the factory's receive buffer, and byte by byte into ours. */
static void command(uint32_t handler, uint8_t cmd, uint8_t len, uint8_t a, uint8_t b) {
    uint8_t f[6] = { UART_HEADER_SIG, cmd, len, a, b };
    uint8_t sum = (uint8_t)(cmd + len + a + (len > 1 ? b : 0));
    f[3 + len] = (uint8_t)~sum;
    B(RX) = cmd; B(RX + 1) = len; B(RX + 2) = a; B(RX + 3) = b;
    CALL(handler, 0);
    for (int i = 0; i < len + 4; i++) {
        USART2->SR = (1u << 5) | (1u << 7);
        USART2->DR = f[i];
        USART2_IRQHandler();
    }
    uart_process_rx();
}

static void can_frame(uint32_t handler, uint32_t id, int at, uint8_t value) {
    CanFrame f;
    uint8_t n;
    const CanDispatchEntry *t = vehicle_get_dispatch_table(1, &n);
    memset(&f, 0, sizeof f);
    f.id = id; f.dlc = 8; f.data[at] = value;
    B(RING + 0x12D) = 0;
    memset((void *)RING, 0, 20);
    W(RING) = id; B(RING + 10) = 8;
    memcpy((void *)(RING + 11), f.data, 8);
    CALL(handler, 0);
    for (int i = 0; i < n; i++) if (t[i].can_id == id) t[i].handler(&f);
}

static int by_bytes(const void *a, const void *b) { return memcmp(a, b, 24); }
int main(int argc, char **argv) {
    static const uint8_t gears[] = { 0x02, 0x02, 0x09, 0x0C, 0x10, 0x10 };
    static const uint8_t keys[] = { 5, 9, 12, 12, 13, 3 };
    static const uint8_t ids[] = { 0, 0, 0, 9, 0x0B, 0x0C, 0x0F, 0x10, 7, 0x11 };
    int steps = 400000, shown[4] = { 0 };
    if (argc != 3) return 2;
    map(argv[1], 0x08000000, 0x10000);
    map(argv[2], 0x20000000, 0x10000);
    map(NULL, 0x40004000, 0x1000);
    map(NULL, 0x40010000, 0x2000);
    hook(0x08007764, (void *)f_event);  hook(0x080078E4, (void *)f_front);
    hook(0x0800823A, (void *)f_uart);
    hook(0x08006C8A, (void *)f_pc12);   hook(0x08006E4A, (void *)f_pb8);
    hook(0x08006C38, (void *)f_pb2);    hook(0x08006C52, (void *)f_pc13);
    hook(0x08006C1A, (void *)f_pc15);   hook(0x08006F0C, (void *)f_pc10);
    hook(0x08006F2A, (void *)f_pa15);
    __builtin___clear_cache((char *)0x08000000, (char *)0x08010000);

    set_lines();
    for (int i = 0; i < 8; i++) CALL(0x08008935, 0);    /* let the DIP switches settle */
    memset((void *)FLAGS, 0, 20);
    for (int i = 0x38; i < 0x46; i++) B(FLAGS + i) = 0;
    H(FLAGS + 0x14) = 0; H(FLAGS + 0x4C) = 0; H(FLAGS + 0x50) = 0;
    B(0x2000003B) = B(0x20000042) = B(0x2000003E) = 0;
    W(0x2000005A) = 0;
    W(0x20000030) = 0;
    B(MODE) = 2; B(MODE + 1) = 1;
    n_events = count[0] = count[1] = 0;
    vehicle_profiles_init();
    screen_init();
    for (int i = 0; i < 7; i++) pins[0][i] = pins[1][i] = 2;
    srand(1);

    for (int n = 0; n < steps; n++) {
        uint32_t dt = (uint32_t)(rand() % 60);
        if (rand() % 400 == 0) dt = 7000;
        now_ms += dt;
        H(FLAGS + 0x14) = (uint16_t)(H(FLAGS + 0x14) > dt ? H(FLAGS + 0x14) - dt : 0);
        for (int o = 0x4C; o <= 0x50; o += 4)
            H(FLAGS + o) = (uint16_t)(H(FLAGS + o) + dt > 0xFFFF ? 0xFFFF : H(FLAGS + o) + dt);
        if (rand() % (ignition ? 3000 : 40) == 0) ignition = !ignition;
        if (rand() % 60 == 0) wire_reverse = !wire_reverse;
        set_lines();
        count[0] = count[1] = 0;

        int what = rand() % 40, a = 0, b = 0;
        if (what < 14) {
            CALL(0x08008935, 0);
            screen_input_task();
        } else if (what < 34) {
            if (what == 14) {
                a = rand() % 3 ? gears[rand() % 6] : 0x00;
                can_frame(0x080092B7, 0x1D0, 2, (uint8_t)a);
                can_frame(0x080092B7, 0x1D0, 2, (uint8_t)a);
            } else if (what == 15) {
                a = (rand() % 4) << 4 | (rand() & 8);
                can_frame(0x0800956B, 0x614, 3, (uint8_t)a);
            }
            send_events();
            CALL(0x0800700D, 0);
            screen_output_task();
        } else if (what < 38) {
            a = keys[rand() % 6]; b = rand() % 3;
            CALL(0x0800688B, (uint32_t)(a << 8 | b));
            screen_key((uint8_t)a, (uint8_t)b);
        } else if (what == 38) {
            if (rand() % 2) command(0x080065D9, 0x82, 1, (uint8_t)(a = rand() % 3), 0);
            else command(0x0800643D, 0x81, 1, 0, 0);
        } else if (rand() % 4 == 0) {
            a = ids[rand() % 10]; b = rand() % 5 ? rand() % 4 : 60;
            command(0x08006469, 0xA0, 2, (uint8_t)a, (uint8_t)b);
        }
        send_events();
        for (int w = 0; w < 2; w++) qsort(frames[w], (size_t)count[w], 24, by_bytes);

        if (pins[1][0] < 2 && pins[1][1] < 2) shown[pins[1][0] * 2 + pins[1][1]]++;
        if (memcmp(pins[0], pins[1], 7) || count[0] != count[1] ||
            memcmp(frames[0], frames[1], 24u * (size_t)count[0]) || B(MODE) != screen_mode()) {
            printf("DIFFERENT at step %d, action %d (%d, %d), mode %u / %u, ignition %d\n",
                   n, what, a, b, B(MODE), screen_mode(), ignition);
            printf("  settings %u %u, gear %u, reverse %u / %d\n", B(FLAGS + 0x3B), B(FLAGS + 0x38),
                   B(FLAGS + 0x13), B(FLAGS + 2), vehicle_reverse());
            for (int w = 0; w < 2; w++) {
                printf("  %s pins", w ? "ours   " : "factory");
                for (int i = 0; i < 7; i++) printf(" %u", pins[w][i]);
                for (int i = 0; i < count[w]; i++) {
                    printf(" |");
                    for (int j = 0; j < frames[w][i][2] + 4; j++) printf(" %02X", frames[w][i][j]);
                }
                puts("");
            }
            return 1;
        }
    }
    printf("  box picture %d, factory picture %d, factory camera %d, neither %d steps\n",
           shown[1], shown[2], shown[3], shown[0]);
    printf("Factory screen switching: all %d steps gave the same result\n", steps);
    return 0;
}
