/*
 * cycler_types.h - shared types for the portable (hardware-independent) app layer.
 *
 * Units are integers on purpose: mV, mA, ms, deci-degC. No floating point in
 * the control/safety path.
 *
 * Sign convention: current > 0 flows INTO the cell (charging),
 *                  current < 0 flows OUT of the cell (discharging).
 */
#ifndef CYCLER_TYPES_H
#define CYCLER_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define CYCLER_NUM_CHANNELS 4u

/* One sample of everything the firmware knows about a channel. */
typedef struct {
    int32_t v_mv;          /* cell voltage, Kelvin-sensed at the holder */
    int32_t i_ma;          /* + charge, - discharge */
    int16_t cell_temp_dc;  /* cell NTC, deci-degC (250 = 25.0 C) */
    int16_t sink_temp_dc;  /* heatsink NTC, deci-degC */
    bool    cell_present;  /* contact / presence detect */
    bool    hw_fault;      /* hardware protection latch is tripped */
} measurement_t;

typedef enum {
    POWER_OFF = 0,
    POWER_CHARGE,     /* CC/CV charge: i_ma is the CC limit, v_limit_mv the CV setpoint */
    POWER_DISCHARGE   /* CC discharge: i_ma is the load current */
} power_mode_t;

/* What the firmware asks the power stage to do. POWER_OFF is the safe state. */
typedef struct {
    power_mode_t mode;
    uint16_t     v_limit_mv;
    uint16_t     i_ma;      /* magnitude, always >= 0 */
} power_cmd_t;

#endif /* CYCLER_TYPES_H */
