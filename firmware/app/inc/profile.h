/*
 * profile.h - a test profile: everything the cycler needs to test one cell.
 *
 * Rates are absolute (mA), not C-rates, because the capacity of salvaged
 * cells is unknown until measured. The C-rate is calculated after the run.
 *
 * The defaults are PLACEHOLDERS for salvaged single-cell Li-ion (4.2 V max).
 * Tune them against real cells before trusting the grades.
 */
#ifndef PROFILE_H
#define PROFILE_H

#include "cycler_types.h"
#include "safety.h"

typedef struct {
    char     name[24];

    /* Charge */
    uint16_t charge_v_mv;           /* CV setpoint                               */
    uint16_t charge_i_ma;           /* CC current                                */
    uint16_t taper_i_ma;            /* CV termination current                    */
    uint32_t taper_hold_ms;         /* current must stay below taper this long   */
    uint16_t precharge_below_mv;    /* below this, precharge first               */
    uint16_t precharge_i_ma;
    int16_t  charge_temp_min_dc;    /* charging allowed only inside this window  */
    int16_t  charge_temp_max_dc;

    /* Discharge */
    uint16_t discharge_cutoff_mv;
    uint16_t discharge_i_ma;

    /* Rest and storage */
    uint32_t rest_ms;               /* rest between charge and discharge, etc.   */
    uint16_t storage_v_mv;          /* 0 = skip the final storage charge         */
    uint16_t storage_i_ma;

    /* Inspection (before any charging) */
    uint16_t reject_below_mv;       /* open-circuit voltage below this: reject   */
    uint16_t reject_above_mv;       /* open-circuit voltage above this: reject   */
    uint32_t inspect_rest_ms;       /* rest used to measure self-discharge       */
    uint16_t max_drift_mv;          /* voltage drop over that rest: reject       */
    uint16_t dcir_pulse_ma;
    uint32_t dcir_pulse_ms;
    uint16_t max_dcir_mohm;         /* DCIR above this: reject                   */

    /* Limits and grading */
    uint32_t max_step_ms;           /* timeout for each charge/discharge step    */
    uint32_t grade_a_min_mah;
    uint32_t grade_b_min_mah;
    uint16_t grade_a_max_dcir_mohm;
} profile_t;

typedef enum {
    PROFILE_OK = 0,
    PROFILE_ERR_CHARGE_V,
    PROFILE_ERR_CHARGE_I,
    PROFILE_ERR_TAPER,
    PROFILE_ERR_PRECHARGE,
    PROFILE_ERR_CUTOFF,
    PROFILE_ERR_DISCHARGE_I,
    PROFILE_ERR_STORAGE,
    PROFILE_ERR_INSPECT,
    PROFILE_ERR_TEMP_WINDOW,
    PROFILE_ERR_TIMEOUT,
    PROFILE_ERR_GRADE
} profile_err_t;

void profile_liion_default(profile_t *p);

/* Validate a profile against the safety limits. Never start with an invalid profile. */
profile_err_t profile_validate(const profile_t *p, const safety_limits_t *limits);

const char *profile_err_name(profile_err_t err);

#endif /* PROFILE_H */
