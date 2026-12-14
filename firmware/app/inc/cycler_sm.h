/*
 * cycler_sm.h - per-channel test state machine.
 *
 *   IDLE -> INSPECT_OCV -> INSPECT_REST -> INSPECT_DCIR -> [PRECHARGE] ->
 *   CHARGE_CC -> CHARGE_CV -> REST -> DISCHARGE -> REST -> [STORAGE] -> DONE
 *
 *   Any inspect/charge failure -> REJECTED (cell is bad, hardware is fine)
 *   Any safety violation       -> FAULT    (latched until cycler_clear())
 *
 * Pure logic: no hardware access, no allocation, no global state. The caller
 * feeds measurements in and applies the returned power command. A NULL
 * measurement while running is a FAULT, so a dead sensor path turns the
 * power stage off.
 */
#ifndef CYCLER_SM_H
#define CYCLER_SM_H

#include "coulomb.h"
#include "cycler_types.h"
#include "profile.h"
#include "safety.h"

typedef enum {
    CS_IDLE = 0,
    CS_INSPECT_OCV,
    CS_INSPECT_REST,
    CS_INSPECT_DCIR,
    CS_PRECHARGE,
    CS_CHARGE_CC,
    CS_CHARGE_CV,
    CS_REST_AFTER_CHARGE,
    CS_DISCHARGE,
    CS_REST_AFTER_DISCHARGE,
    CS_STORAGE,
    CS_DONE,
    CS_REJECTED,
    CS_FAULT
} cycler_state_t;

typedef enum {
    REJECT_NONE = 0,
    REJECT_LOW_VOLTAGE,
    REJECT_HIGH_VOLTAGE,
    REJECT_SELF_DISCHARGE,
    REJECT_HIGH_DCIR,
    REJECT_PRECHARGE_TIMEOUT,
    REJECT_CHARGE_TIMEOUT
} reject_reason_t;

typedef enum {
    GRADE_NONE = 0,
    GRADE_A,
    GRADE_B,
    GRADE_REJECT
} grade_t;

/* Everything the log needs for one cell. */
typedef struct {
    uint16_t        ocv_mv;            /* open-circuit voltage at insertion        */
    int16_t         drift_mv;          /* voltage drop over the inspect rest       */
    bool            dcir_valid;
    uint16_t        dcir_mohm;
    uint16_t        charge_cut_mv;     /* voltage at CV termination                */
    uint16_t        charge_i_ma;       /* rates used (C-rate is derived later)     */
    uint16_t        discharge_i_ma;
    uint16_t        discharge_cutoff_mv;
    uint32_t        capacity_mah;      /* discharge phase only                     */
    uint32_t        energy_mwh;
    uint16_t        nominal_mv;        /* energy / charge                          */
    uint16_t        end_v_mv;
    grade_t         grade;
    reject_reason_t reject_reason;
    fault_t         fault;
} cycler_result_t;

typedef struct {
    profile_t        profile;
    safety_limits_t  limits;
    cycler_state_t   state;
    uint32_t         state_entry_ms;
    power_mode_t     last_mode;
    coulomb_t        acc;
    cycler_result_t  result;
    int32_t          v_after_inspect_rest_mv;
    uint32_t         taper_since_ms;
    bool             taper_active;
    uint8_t          below_cutoff_count;
    uint8_t          settle_ticks;   /* ticks left after a mode change */
} cycler_t;

void cycler_init(cycler_t *c, const profile_t *profile, const safety_limits_t *limits);

/* Start a test. Fails (false) unless IDLE and the profile validates. */
bool cycler_start(cycler_t *c, uint32_t now_ms);

/* Stop and return to IDLE with the power stage off. */
void cycler_abort(cycler_t *c);

/* Leave DONE / REJECTED / FAULT and return to IDLE. */
void cycler_clear(cycler_t *c);

/*
 * One step. `m` may be NULL (measurement unavailable). `cmd` is always written;
 * POWER_OFF whenever the channel is not actively testing.
 */
void cycler_step(cycler_t *c, const measurement_t *m, uint32_t now_ms, power_cmd_t *cmd);

bool cycler_is_running(const cycler_t *c);
const char *cycler_state_name(cycler_state_t s);
const char *reject_reason_name(reject_reason_t r);

#endif /* CYCLER_SM_H */
