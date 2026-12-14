#include "cycler_sm.h"

#include <string.h>

/* CC -> CV hand-off is done by the analog loop; the state machine only labels it. */
#define CV_ENTER_MARGIN_MV 30
/* Debounce for the discharge cutoff: consecutive samples at or below cutoff. */
#define CUTOFF_DEBOUNCE_SAMPLES 3u

static void enter(cycler_t *c, cycler_state_t s, uint32_t now_ms)
{
    c->state          = s;
    c->state_entry_ms = now_ms;
}

static void fault(cycler_t *c, fault_t f, uint32_t now_ms)
{
    c->result.fault = f;
    c->result.grade = GRADE_REJECT;
    enter(c, CS_FAULT, now_ms);
}

static void reject(cycler_t *c, reject_reason_t r, uint32_t now_ms)
{
    c->result.reject_reason = r;
    c->result.grade         = GRADE_REJECT;
    enter(c, CS_REJECTED, now_ms);
}

static bool is_charging_state(cycler_state_t s)
{
    return s == CS_PRECHARGE || s == CS_CHARGE_CC || s == CS_CHARGE_CV || s == CS_STORAGE;
}

static grade_t compute_grade(const cycler_t *c)
{
    const profile_t *p = &c->profile;
    const cycler_result_t *r = &c->result;
    const bool dcir_ok_a = !r->dcir_valid || r->dcir_mohm <= p->grade_a_max_dcir_mohm;

    if (r->capacity_mah >= p->grade_a_min_mah && dcir_ok_a) {
        return GRADE_A;
    }
    if (r->capacity_mah >= p->grade_b_min_mah) {
        return GRADE_B;
    }
    return GRADE_REJECT;
}

/* Power command implied by the current state. */
static void fill_cmd(const cycler_t *c, power_cmd_t *cmd)
{
    const profile_t *p = &c->profile;

    cmd->mode       = POWER_OFF;
    cmd->v_limit_mv = 0;
    cmd->i_ma       = 0;

    switch (c->state) {
    case CS_INSPECT_DCIR:
        cmd->mode = POWER_DISCHARGE;
        cmd->i_ma = p->dcir_pulse_ma;
        break;
    case CS_PRECHARGE:
        cmd->mode       = POWER_CHARGE;
        cmd->v_limit_mv = p->charge_v_mv;
        cmd->i_ma       = p->precharge_i_ma;
        break;
    case CS_CHARGE_CC:
    case CS_CHARGE_CV:
        cmd->mode       = POWER_CHARGE;
        cmd->v_limit_mv = p->charge_v_mv;
        cmd->i_ma       = p->charge_i_ma;
        break;
    case CS_DISCHARGE:
        cmd->mode = POWER_DISCHARGE;
        cmd->i_ma = p->discharge_i_ma;
        break;
    case CS_STORAGE:
        cmd->mode       = POWER_CHARGE;
        cmd->v_limit_mv = p->storage_v_mv;
        cmd->i_ma       = p->storage_i_ma;
        break;
    default:
        break; /* every other state is OFF */
    }
}

void cycler_init(cycler_t *c, const profile_t *profile, const safety_limits_t *limits)
{
    memset(c, 0, sizeof(*c));
    c->profile = *profile;
    c->limits  = *limits;
    c->state   = CS_IDLE;
    coulomb_reset(&c->acc);
}

bool cycler_start(cycler_t *c, uint32_t now_ms)
{
    if (c->state != CS_IDLE) {
        return false;
    }
    if (profile_validate(&c->profile, &c->limits) != PROFILE_OK) {
        return false;
    }
    memset(&c->result, 0, sizeof(c->result));
    c->result.charge_i_ma         = c->profile.charge_i_ma;
    c->result.discharge_i_ma      = c->profile.discharge_i_ma;
    c->result.discharge_cutoff_mv = c->profile.discharge_cutoff_mv;
    c->taper_active        = false;
    c->below_cutoff_count  = 0;
    c->settle_ticks        = 0;
    c->last_mode           = POWER_OFF;
    coulomb_reset(&c->acc);
    enter(c, CS_INSPECT_OCV, now_ms);
    return true;
}

void cycler_abort(cycler_t *c)
{
    c->last_mode = POWER_OFF;
    c->state     = CS_IDLE;
}

void cycler_clear(cycler_t *c)
{
    if (c->state == CS_DONE || c->state == CS_REJECTED || c->state == CS_FAULT) {
        c->last_mode = POWER_OFF;
        c->state     = CS_IDLE;
    }
}

bool cycler_is_running(const cycler_t *c)
{
    return c->state != CS_IDLE && c->state != CS_DONE
        && c->state != CS_REJECTED && c->state != CS_FAULT;
}

void cycler_step(cycler_t *c, const measurement_t *m, uint32_t now_ms, power_cmd_t *cmd)
{
    const profile_t *p = &c->profile;

    if (cycler_is_running(c)) {
        const uint32_t elapsed = now_ms - c->state_entry_ms;

        if (m == NULL) {
            fault(c, FAULT_NO_MEASUREMENT, now_ms);
        } else {
            fault_t f = safety_check(&c->limits, m, c->last_mode, c->settle_ticks > 0u);
            if (f == FAULT_NONE && is_charging_state(c->state)
                && (m->cell_temp_dc < p->charge_temp_min_dc
                    || m->cell_temp_dc > p->charge_temp_max_dc)) {
                f = FAULT_CHARGE_TEMP_WINDOW;
            }
            if (f != FAULT_NONE) {
                fault(c, f, now_ms);
            }
        }

        if (cycler_is_running(c)) { /* still running after the safety checks */
            coulomb_update(&c->acc, m->i_ma, m->v_mv, now_ms);

            switch (c->state) {
            case CS_INSPECT_OCV:
                if (m->v_mv < (int32_t)p->reject_below_mv) {
                    reject(c, REJECT_LOW_VOLTAGE, now_ms);
                } else if (m->v_mv > (int32_t)p->reject_above_mv) {
                    reject(c, REJECT_HIGH_VOLTAGE, now_ms);
                } else {
                    c->result.ocv_mv = (uint16_t)m->v_mv;
                    enter(c, CS_INSPECT_REST, now_ms);
                }
                break;

            case CS_INSPECT_REST:
                if (elapsed >= p->inspect_rest_ms) {
                    c->result.drift_mv = (int16_t)((int32_t)c->result.ocv_mv - m->v_mv);
                    c->v_after_inspect_rest_mv = m->v_mv;
                    if (c->result.drift_mv > (int16_t)p->max_drift_mv) {
                        reject(c, REJECT_SELF_DISCHARGE, now_ms);
                    } else if (m->v_mv < (int32_t)p->precharge_below_mv) {
                        /* Too low for a current pulse: skip DCIR, precharge first. */
                        c->result.dcir_valid = false;
                        enter(c, CS_PRECHARGE, now_ms);
                    } else {
                        enter(c, CS_INSPECT_DCIR, now_ms);
                    }
                }
                break;

            case CS_INSPECT_DCIR:
                if (elapsed >= p->dcir_pulse_ms) {
                    const int32_t i_load = (m->i_ma < -1) ? -m->i_ma : 1;
                    const int32_t sag_mv = c->v_after_inspect_rest_mv - m->v_mv;
                    const int32_t dcir   = (sag_mv > 0) ? (sag_mv * 1000) / i_load : 0;

                    c->result.dcir_valid = true;
                    c->result.dcir_mohm  = (uint16_t)((dcir > 65535) ? 65535 : dcir);
                    if (c->result.dcir_mohm > p->max_dcir_mohm) {
                        reject(c, REJECT_HIGH_DCIR, now_ms);
                    } else if (m->v_mv < (int32_t)p->precharge_below_mv) {
                        enter(c, CS_PRECHARGE, now_ms);
                    } else {
                        enter(c, CS_CHARGE_CC, now_ms);
                    }
                }
                break;

            case CS_PRECHARGE:
                if (m->v_mv >= (int32_t)p->precharge_below_mv) {
                    enter(c, CS_CHARGE_CC, now_ms);
                } else if (elapsed > p->max_step_ms) {
                    reject(c, REJECT_PRECHARGE_TIMEOUT, now_ms);
                }
                break;

            case CS_CHARGE_CC:
                if (m->v_mv >= (int32_t)p->charge_v_mv - CV_ENTER_MARGIN_MV) {
                    c->taper_active = false;
                    enter(c, CS_CHARGE_CV, now_ms);
                } else if (elapsed > p->max_step_ms) {
                    reject(c, REJECT_CHARGE_TIMEOUT, now_ms);
                }
                break;

            case CS_CHARGE_CV:
                if (m->i_ma < (int32_t)p->taper_i_ma) {
                    if (!c->taper_active) {
                        c->taper_active   = true;
                        c->taper_since_ms = now_ms;
                    }
                    if (now_ms - c->taper_since_ms >= p->taper_hold_ms) {
                        c->result.charge_cut_mv = (uint16_t)m->v_mv;
                        enter(c, CS_REST_AFTER_CHARGE, now_ms);
                    }
                } else {
                    c->taper_active = false;
                }
                if (c->state == CS_CHARGE_CV && elapsed > p->max_step_ms) {
                    reject(c, REJECT_CHARGE_TIMEOUT, now_ms);
                }
                break;

            case CS_REST_AFTER_CHARGE:
                if (elapsed >= p->rest_ms) {
                    coulomb_reset(&c->acc);           /* count the discharge phase only */
                    coulomb_update(&c->acc, m->i_ma, m->v_mv, now_ms);
                    c->below_cutoff_count = 0;
                    enter(c, CS_DISCHARGE, now_ms);
                }
                break;

            case CS_DISCHARGE:
                if (m->v_mv <= (int32_t)p->discharge_cutoff_mv) {
                    if (c->below_cutoff_count < 255u) {
                        c->below_cutoff_count++;
                    }
                } else {
                    c->below_cutoff_count = 0;
                }
                if (c->below_cutoff_count >= CUTOFF_DEBOUNCE_SAMPLES) {
                    c->result.capacity_mah = coulomb_out_mah(&c->acc);
                    c->result.energy_mwh   = coulomb_out_mwh(&c->acc);
                    c->result.nominal_mv   = (uint16_t)coulomb_nominal_mv(&c->acc);
                    c->result.end_v_mv     = (uint16_t)m->v_mv;
                    c->result.grade        = compute_grade(c);
                    enter(c, CS_REST_AFTER_DISCHARGE, now_ms);
                } else if (elapsed > p->max_step_ms) {
                    fault(c, FAULT_TIMEOUT, now_ms);
                }
                break;

            case CS_REST_AFTER_DISCHARGE:
                if (elapsed >= p->rest_ms) {
                    enter(c, (p->storage_v_mv != 0u) ? CS_STORAGE : CS_DONE, now_ms);
                }
                break;

            case CS_STORAGE:
                if (m->v_mv >= (int32_t)p->storage_v_mv) {
                    enter(c, CS_DONE, now_ms);
                } else if (elapsed > p->max_step_ms) {
                    fault(c, FAULT_TIMEOUT, now_ms);
                }
                break;

            default:
                break;
            }
        }
    }

    fill_cmd(c, cmd);
    if (cmd->mode != c->last_mode) {
        c->settle_ticks = 2u;
    } else if (c->settle_ticks > 0u) {
        c->settle_ticks--;
    }
    c->last_mode = cmd->mode;
}

const char *cycler_state_name(cycler_state_t s)
{
    switch (s) {
    case CS_IDLE:                 return "idle";
    case CS_INSPECT_OCV:          return "inspect-ocv";
    case CS_INSPECT_REST:         return "inspect-rest";
    case CS_INSPECT_DCIR:         return "inspect-dcir";
    case CS_PRECHARGE:            return "precharge";
    case CS_CHARGE_CC:            return "charge-cc";
    case CS_CHARGE_CV:            return "charge-cv";
    case CS_REST_AFTER_CHARGE:    return "rest-after-charge";
    case CS_DISCHARGE:            return "discharge";
    case CS_REST_AFTER_DISCHARGE: return "rest-after-discharge";
    case CS_STORAGE:              return "storage";
    case CS_DONE:                 return "done";
    case CS_REJECTED:             return "rejected";
    case CS_FAULT:                return "fault";
    default:                      return "unknown";
    }
}

const char *reject_reason_name(reject_reason_t r)
{
    switch (r) {
    case REJECT_NONE:               return "none";
    case REJECT_LOW_VOLTAGE:        return "low-voltage";
    case REJECT_HIGH_VOLTAGE:       return "high-voltage";
    case REJECT_SELF_DISCHARGE:     return "self-discharge";
    case REJECT_HIGH_DCIR:          return "high-dcir";
    case REJECT_PRECHARGE_TIMEOUT:  return "precharge-timeout";
    case REJECT_CHARGE_TIMEOUT:     return "charge-timeout";
    default:                        return "unknown";
    }
}
