/* The factory MCU pretends to be the touch panel on a second bus, I2C2 (PB10 SCL, PB11
 * SDA), and always answers "nobody is touching" (0x0800B212, 0x0800B324; findings 55).
 * The reader is probably the factory head unit, kept quiet while the box has the
 * screen. That is inferred: nothing on the bench is on this bus. */
#include "touch_relay.h"
#include "gpio_driver.h"
#include "stm32f105.h"

extern uint32_t system_millis(void);

#define START_MS  200U      /* 0x0800B57C */

/* 0x200000AC as the factory leaves it. Nothing ever changes it. */
static const uint8_t k_idle[16] = { 0x36, 0x02, 0x6D, 0x01, 0, 0, 0, 0, 0, 0xFF };

static bool    s_started;
static uint8_t s_variant;
static uint8_t s_received;      /* register address bytes so far */
static uint8_t s_first;
static uint8_t s_start, s_next; /* where in k_idle the reader is */

static void select_register(uint8_t byte) {
    if (s_variant == 2) {               /* 16-bit address, 0x22 then 0x01 */
        if (s_received == 0) s_first = byte;
        else if (s_received == 1 && s_first == 0x22 && byte == 0x01) s_start = 9;
        if (s_received < 2) s_received++;
        return;
    }
    if (s_received != 0) return;
    s_received = 1;
    if (byte == 0x08) s_start = 0;
    else if (byte == 0x20) s_start = 4;
    else if (byte == 0x2B) s_start = 8;
}

static void send_next(void) {
    uint8_t at = (uint8_t)(s_start + s_next);
    I2C2->DR = (at < sizeof k_idle) ? k_idle[at] : 0;
    if (s_next < 255) s_next++;
}

void I2C2_EV_IRQHandler(void) {
    uint32_t sr1 = I2C2->SR1;
    if (sr1 & (1UL << 1)) {             /* ADDR: our address, cleared by reading SR2 */
        uint32_t sr2 = I2C2->SR2;
        s_next = 0;
        if (sr2 & (1UL << 2)) send_next();
        else s_received = 0;
        return;
    }
    if (sr1 & (1UL << 6)) select_register((uint8_t)I2C2->DR);
    if (sr1 & (1UL << 4)) I2C2->CR1 |= (1UL << 0);   /* STOPF: cleared by writing CR1 */
    else if (sr1 & (1UL << 7)) send_next();
}

void I2C2_ER_IRQHandler(void) {
    I2C2->SR1 = 0;      /* clears the error flags, the only bits that can be written */
}

void touch_relay_task(void) {
    if (s_started || system_millis() < START_MS) return;
    s_variant = gpio_get_board_variant();
    if (s_variant == 0) return;
    s_started = true;

    RCC->APB1ENR |= (1UL << 22);
    I2C2->CR1 = (1UL << 15);
    I2C2->CR1 = 0;
    I2C2->CR2 = 36;                             /* bus clock in MHz */
    I2C2->TRISE = 11;
    I2C2->CCR = 0x801E;                         /* 400 kHz */
    I2C2->OAR1 = (1UL << 14) | (s_variant == 2 ? 0x98UL : 0xBAUL);
    GPIOB->CRH = (GPIOB->CRH & ~0x0000FF00UL) | 0x0000FF00UL;  /* open drain, to I2C2 */
    I2C2->CR1 = (1UL << 0) | (1UL << 10);       /* on, acknowledge */
    I2C2->CR2 |= (7UL << 8);                    /* event, buffer and error interrupts */
    nvic_enable_irq(33);
    nvic_enable_irq(34);
}
