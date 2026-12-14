/*
 * safety.h - firmware safety limits and checks (software layer of the
 * layered protection; see docs/requirements.md, SAF-*).
 *
 * The analog hardware trips (SAF-001..004) are the authoritative protection.
 * These checks are a second, earlier layer. Software limits are deliberately
 * tighter than the hardware trip points so software acts first.
 *
 * Do NOT loosen these limits to make a profile pass. Change the requirement
 * first (docs/requirements.md), then the limit, then the tests.
 */
#ifndef SAFETY_H
#define SAFETY_H

#include "cycler_types.h"

typedef struct {
    uint16_t v_max_mv;                 /* fault if cell voltage exceeds this, any mode   */
    uint16_t v_min_discharge_mv;       /* fault if below this while discharging           */
    uint16_t i_fault_ma;               /* fault if |current| exceeds this                 */
    uint16_t i_off_max_ma;             /* fault if |current| exceeds this while OFF       */
    int16_t  cell_temp_max_dc;         /* fault above this cell temperature               */
    int16_t  sink_temp_max_dc;         /* fault above this heatsink temperature           */
    uint16_t charge_v_max_mv;          /* highest CV setpoint a profile may request       */
    uint16_t discharge_cutoff_min_mv;  /* lowest discharge cutoff a profile may request   */
    uint16_t i_profile_max_ma;         /* highest current a profile may request           */
} safety_limits_t;

typedef enum {
    FAULT_NONE = 0,
    FAULT_OVERVOLTAGE,
    FAULT_UNDERVOLTAGE,
    FAULT_OVERCURRENT,
    FAULT_LEAKAGE_WHILE_OFF,
    FAULT_OVERTEMP_CELL,
    FAULT_OVERTEMP_SINK,
    FAULT_CHARGE_TEMP_WINDOW,
    FAULT_HW_TRIP,
    FAULT_NO_MEASUREMENT,
    FAULT_CELL_REMOVED,
    FAULT_TIMEOUT,
    FAULT_BAD_PROFILE
} fault_t;

/* Defaults for single-cell Li-ion (LCO/NMC, 4.2 V max). */
void safety_limits_default(safety_limits_t *limits);

/*
 * Check one measurement against the limits. `mode` is the mode the channel
 * was last commanded to. `settling` is true for the few ticks right after a
 * mode change, when the current is still decaying; it only suppresses the
 * leakage-while-off check. Returns FAULT_NONE or the first fault found.
 */
fault_t safety_check(const safety_limits_t *limits, const measurement_t *m,
                     power_mode_t mode, bool settling);

const char *fault_name(fault_t fault);

#endif /* SAFETY_H */
