/* Listen-only CAN recorder for the MCU. It runs from SRAM and never touches flash.
 *
 * It can't send, for two separate reasons:
 *  - both controllers are in silent mode (BTR.SILM), so they don't acknowledge or report errors;
 *  - the transmit pins PA12 and PB13 stay inputs, so nothing reaches the transceiver.
 * can_record.py loads it through the debug probe and reads the frames out. */
#include "stm32f105.h"
#include "recorder.h"

#define INFO ((RecInfo *)REC_INFO_ADDR)
#define RING ((RecFrame *)REC_RING_ADDR)
#define DWT_CYCCNT (*(volatile uint32_t *)0xE0001004UL)
#define DWT_CTRL   (*(volatile uint32_t *)0xE0001000UL)
#define DEMCR      (*(volatile uint32_t *)0xE000EDFCUL)

#ifndef WAIT_LOOPS
#define WAIT_LOOPS 200000u          /* about 0.2 s */
#endif
#define SILENT (1UL << 31)
/* 500 kbit/s. Crystal: 25 MHz / 5 / (1+7+2). Internal: 8 MHz / 1 / (1+12+3). */
#define BTR_25MHZ (SILENT | (0UL << 24) | (1UL << 20) | (6UL << 16) | 4UL)
#define BTR_8MHZ  (SILENT | (0UL << 24) | (2UL << 20) | (11UL << 16) | 0UL)

static uint32_t cycles_per_ms, last_cycle;

static void clock_start(void) {
    RCC->CR |= 1UL << 16;                                   /* crystal on */
    uint32_t n = WAIT_LOOPS;
    while (!(RCC->CR & (1UL << 17)) && --n) {}
    INFO->clock_ok = n != 0;
    if (n) {
        RCC->CFGR = 1;                                      /* run from it, no dividers */
        while (((RCC->CFGR >> 2) & 3) != 1) {}
    }
    cycles_per_ms = n ? 25000 : 8000;
    DEMCR |= 1UL << 24;
    DWT_CTRL |= 1;
    last_cycle = DWT_CYCCNT;
}

static bool wait_init_mode(CAN_TypeDef *can, uint32_t want) {
    uint32_t n = WAIT_LOOPS;
    while ((can->MSR & 1) != want && --n) {}
    return n != 0;
}

static bool can_start(CAN_TypeDef *can, int bank) {
    can->MCR = (1UL << 6) | 1;                              /* recover by itself, init mode, awake */
    if (!wait_init_mode(can, 1)) return false;
    can->BTR = INFO->clock_ok ? BTR_25MHZ : BTR_8MHZ;
    can->IER = 0;
    /* One filter that accepts everything. CAN1 owns the filters of both. */
    CAN1->FMR |= 1;
    CAN1->FA1R &= ~(1UL << bank);
    CAN1->FS1R |= 1UL << bank;
    CAN1->FM1R &= ~(1UL << bank);
    CAN1->FFA1R &= ~(1UL << bank);
    CAN1->sFilterRegister[bank].FR1 = 0;
    CAN1->sFilterRegister[bank].FR2 = 0;
    CAN1->FA1R |= 1UL << bank;
    CAN1->FMR &= ~1UL;
    can->MCR &= ~1UL;
    /* Leaving init mode needs a quiet moment on the bus, so an unconnected bus fails here. */
    return wait_init_mode(can, 0);
}

static void pins_start(void) {
    RCC->APB2ENR |= (1UL << 0) | (1UL << 2) | (1UL << 3);   /* AFIO, GPIOA, GPIOB */
    /* PA11/PA12 and PB12/PB13: receive and transmit, all four as inputs with pull-ups. */
    GPIOA->ODR |= (1UL << 11) | (1UL << 12);
    GPIOA->CRH = (GPIOA->CRH & ~(0xFFUL << 12)) | (0x88UL << 12);
    GPIOB->ODR |= (1UL << 12) | (1UL << 13);
    GPIOB->CRH = (GPIOB->CRH & ~(0xFFUL << 16)) | (0x88UL << 16);
    RCC->APB1ENR |= (1UL << 25) | (1UL << 26);
}

static void tick(void) {
    while (DWT_CYCCNT - last_cycle >= cycles_per_ms) {
        last_cycle += cycles_per_ms;
        INFO->ms++;
    }
}

static void receive(CAN_TypeDef *can, int bus) {
    uint32_t rf = can->RF0R;
    if (rf & (1UL << 5)) return;                            /* still releasing the last one */
    if (rf & (1UL << 4)) {
        INFO->overrun[bus]++;
        can->RF0R = 1UL << 4;
    }
    if (!(rf & 3)) return;
    uint32_t rir = can->sFIFOMailBox[0].RIR;
    uint32_t dlc = can->sFIFOMailBox[0].RDTR & 0xF;
    RecFrame *f = &RING[INFO->written % REC_RING_FRAMES];
    f->time_dlc = (INFO->ms & 0x0FFFFFFF) | (dlc << 28);
    f->id = ((rir & 4) ? (1UL << 31) | (rir >> 3) : rir >> 21) |
            ((uint32_t)bus << 30) | ((rir & 2) ? 1UL << 29 : 0);
    f->data[0] = can->sFIFOMailBox[0].RDLR;
    f->data[1] = can->sFIFOMailBox[0].RDHR;
    can->RF0R = 1UL << 5;
    INFO->written++;                                        /* only now may the PC read it */
}

void recorder_main(void) {
    for (uint32_t i = 0; i < sizeof(RecInfo) / 4; i++) ((volatile uint32_t *)INFO)[i] = 0;
    clock_start();
    pins_start();
    if (!can_start(CAN1, 0)) INFO->init_failed |= 1;
    if (!can_start(CAN2, 14)) INFO->init_failed |= 2;
    INFO->magic = REC_MAGIC;
    for (;;) {
        tick();
        IWDG->KR = 0xAAAA;                                  /* in case the watchdog is always on */
        receive(CAN1, 0);
        receive(CAN2, 1);
        INFO->esr[0] = CAN1->ESR;
        INFO->esr[1] = CAN2->ESR;
    }
}

#ifndef HOST_TEST
__attribute__((section(".vectors"), used))
void (*const vectors[2])(void) = { (void (*)(void))REC_RING_ADDR, recorder_main };
#endif
