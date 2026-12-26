#ifndef SCREEN_SWITCH_H
#define SCREEN_SWITCH_H

#include <stdint.h>
#include <stdbool.h>

/* Which picture is on the car's screen, the factory head unit's or this box's, and
 * the HOME long press that swaps them. Follows the factory app (findings section 55).
 * "make test-factory" runs its code beside this one. */
#define SCREEN_BOX      1
#define SCREEN_FACTORY  2

#define SCREEN_INPUT_INTERVAL_MS   35   /* factory task 0x08008934 */
#define SCREEN_OUTPUT_INTERVAL_MS  50   /* factory task 0x0800700C */

/* Names say what each output did in the factory's logic, not what it's wired to. */
typedef enum {
    SCREEN_PIN_PC12,    /* low = box picture, high = factory picture or factory camera */
    SCREEN_PIN_PB8,     /* high whenever the box's picture or a camera is shown */
    SCREEN_PIN_PB2,
    SCREEN_PIN_PC13,
    SCREEN_PIN_PC15,    /* these three pick the reversing and side cameras */
    SCREEN_PIN_PC10,
    SCREEN_PIN_PA15,
} screen_pin_t;

void screen_init(void);
uint8_t screen_mode(void);
void screen_select(bool box);               /* CMD 0x82 from Linux */
void screen_camera_off(void);               /* until screen_output_task() next decides */
void screen_key(uint8_t key, uint8_t state);/* every button, before it goes to Linux */
void screen_input_task(void);               /* ignition and the wired reverse input */
void screen_output_task(void);              /* sets the outputs */
bool screen_ignition_on(void);
bool screen_holdoff_done(void);             /* 6 s after the ignition comes on */
bool screen_wired_camera(void);             /* camera type 2: the reverse wire is active */
void screen_send_report(void);              /* CMD 0x12 */

/* Supplied by gpio_driver.c. */
void gpio_screen_pin(screen_pin_t pin, bool high);
bool gpio_get_reverse_wire(void);           /* PB9, low = reverse */

#endif
