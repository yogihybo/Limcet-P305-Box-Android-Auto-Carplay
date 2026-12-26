/* Runs recorder.c on the PC against simulated registers and checks that it hears everything and can't send. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#define WAIT_LOOPS 4000000000u          /* the PC may not run the simulation at once */
#include "recorder.c"

#define CHECK(c) do { if (!(c)) { printf("FAILED: %s\n", #c); exit(1); } } while (0)
#define SENT 5000           /* more than the ring holds, so it wraps */

static void map(uintptr_t at, size_t size) {
    void *p = mmap((void *)at, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p != (void *)at) { perror("mmap"); exit(1); }
}

/* The parts of the hardware the recorder waits for. One thread, and it only writes what the recorder isn't writing. */
static void *hardware(void *x) {
    volatile uint8_t *cr = (volatile uint8_t *)&RCC->CR, *cfgr = (volatile uint8_t *)&RCC->CFGR;
    for (;;) {
        DWT_CYCCNT += 25;
        CAN1->MSR = CAN1->MCR & 1;
        CAN2->MSR = CAN2->MCR & 1;
        if (cr[2] == 1) cr[2] = 3;                  /* crystal on, so ready */
        if (cfgr[0] == 1) cfgr[0] = 5;              /* switched to it */
    }
    return x;
}

static void send(CAN_TypeDef *can, uint32_t rir, uint32_t dlc, uint32_t lo, uint32_t hi) {
    can->sFIFOMailBox[0].RIR = rir;
    can->sFIFOMailBox[0].RDTR = dlc;
    can->sFIFOMailBox[0].RDLR = lo;
    can->sFIFOMailBox[0].RDHR = hi;
    __sync_synchronize();
    can->RF0R = 1;
    while (!(can->RF0R & (1UL << 5))) {}
    can->RF0R = 0;
}

static void *run(void *x) { recorder_main(); return x; }

int main(int argc, char **argv) {
    (void)argc;
    pthread_t t;
    map(0x20000000, 0x10000);
    map(0x40000000, 0x30000);
    map(0xE0000000, 0x50000);
    GPIOA->CRH = GPIOB->CRH = 0x44444444;           /* reset values */
    pthread_create(&t, 0, hardware, 0);
    pthread_create(&t, 0, run, 0);
    while (INFO->magic != REC_MAGIC) usleep(1000);

    CHECK(INFO->clock_ok == 1 && INFO->init_failed == 0);
    /* Can't send: silent mode, and the transmit pins are inputs. */
    CHECK((CAN1->BTR >> 31) == 1 && (CAN2->BTR >> 31) == 1);
    CHECK(((GPIOA->CRH >> 16) & 3) == 0 && ((GPIOB->CRH >> 20) & 3) == 0);
    /* 500 kbit/s exactly, at both clocks. */
    uint32_t b[2] = { BTR_25MHZ, BTR_8MHZ }, hz[2] = { 25000000, 8000000 };
    for (int i = 0; i < 2; i++) {
        uint32_t tq = 3 + ((b[i] >> 16) & 15) + ((b[i] >> 20) & 7);
        CHECK(hz[i] % (((b[i] & 1023) + 1) * tq) == 0 && hz[i] / (((b[i] & 1023) + 1) * tq) == 500000);
    }
    CHECK((GPIOA->CRH & 0xFFF00FFF) == 0x44400444);  /* other pins untouched */

    for (uint32_t i = 0; i < SENT; i++) {
        if (i % 3) send(CAN1, 0x0B4u << 21, 8, i, ~i);
        else       send(CAN2, (0x18DAF110u << 3) | 4, 4, i, 0);
    }
    CAN1->RF0R = 1UL << 4;                          /* overrun, nothing waiting */
    usleep(20000);
    CHECK(INFO->written == SENT);
    CHECK(INFO->overrun[0] >= 1 && INFO->overrun[1] == 0);
    CHECK(INFO->ms > 0);
    for (int m = 0; m < 3; m++) CHECK(CAN1->sTxMailBox[m].TIR == 0 && CAN2->sTxMailBox[m].TIR == 0);

    FILE *f = fopen(argv[1], "wb");
    CHECK(f && fwrite((void *)REC_RING_ADDR, 1, 0xE000, f) == 0xE000);
    fclose(f);
    puts("recorder: ok");
    exit(0);
}
