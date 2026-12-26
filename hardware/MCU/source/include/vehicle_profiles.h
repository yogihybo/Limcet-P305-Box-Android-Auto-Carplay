#ifndef VEHICLE_PROFILES_H
#define VEHICLE_PROFILES_H

#include "can_driver.h"

/* CAN IDs the Prado's factory app accepts (its table is at 0x0800B9F4).
 * Four were read from the chip. The two marked "inferred" weren't readable, but the
 * factory's bit tests match these IDs in opendbc and in a stock Tacoma decoder
 * (docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md, section 52). */
#define TOYOTA_CAN_STEERING         0x025
#define TOYOTA_CAN_GEAR_HYBRID      0x127   /* inferred */
#define TOYOTA_CAN_GEAR             0x1D0
#define TOYOTA_CAN_PARKING_SENSORS  0x396
#define TOYOTA_CAN_INDICATORS       0x614   /* inferred */
#define TOYOTA_CAN_LIGHTS           0x622

/* Same numbers as the factory's gear byte (0x200001BC + 0x13). */
#define VEHICLE_GEAR_UNKNOWN  0
#define VEHICLE_GEAR_P        1
#define VEHICLE_GEAR_R        2
#define VEHICLE_GEAR_N        3
#define VEHICLE_GEAR_D        4

#define VEHICLE_INDICATOR_LEFT    0x01
#define VEHICLE_INDICATOR_RIGHT   0x02
#define VEHICLE_INDICATOR_HAZARD  0x04

extern uint8_t g_vehicle_gear;
extern uint8_t g_vehicle_indicators;

void vehicle_profiles_init(void);
bool vehicle_reverse(void);
void vehicle_set_wired_reverse(bool reverse);   /* from the PB9 wire; sends nothing */
void vehicle_ignore_can_reverse(bool ignore);   /* the wire is in charge */
const CanDispatchEntry* vehicle_get_dispatch_table(uint8_t mode, uint8_t *out_count);

#endif /* VEHICLE_PROFILES_H */
