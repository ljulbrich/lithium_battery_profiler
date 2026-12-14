#include "profile.h"

#include <string.h>

void profile_liion_default(profile_t *p)
{
    memset(p, 0, sizeof(*p));
    strncpy(p->name, "liion-vape-default", sizeof(p->name) - 1u);

    p->charge_v_mv          = 4200;
    p->charge_i_ma          = 500;
    p->taper_i_ma           = 50;
    p->taper_hold_ms        = 60u * 1000u;
    p->precharge_below_mv   = 2800;
    p->precharge_i_ma       = 50;
    p->charge_temp_min_dc   = 100;   /* 10.0 C */
    p->charge_temp_max_dc   = 450;   /* 45.0 C */

    p->discharge_cutoff_mv  = 3000;
    p->discharge_i_ma       = 500;

    p->rest_ms              = 30u * 60u * 1000u;
    p->storage_v_mv         = 3800;
    p->storage_i_ma         = 250;

    p->reject_below_mv      = 2000;
    p->reject_above_mv      = 4250;
    p->inspect_rest_ms      = 10u * 60u * 1000u;
    p->max_drift_mv         = 15;
    p->dcir_pulse_ma        = 500;
    p->dcir_pulse_ms        = 1000;
    p->max_dcir_mohm        = 400;

    p->max_step_ms          = 8u * 60u * 60u * 1000u;
    p->grade_a_min_mah      = 1000;
    p->grade_b_min_mah      = 500;
    p->grade_a_max_dcir_mohm = 150;
}

profile_err_t profile_validate(const profile_t *p, const safety_limits_t *l)
{
    if (p->charge_v_mv == 0u || p->charge_v_mv > l->charge_v_max_mv) {
        return PROFILE_ERR_CHARGE_V;
    }
    if (p->charge_i_ma == 0u || p->charge_i_ma > l->i_profile_max_ma) {
        return PROFILE_ERR_CHARGE_I;
    }
    if (p->taper_i_ma == 0u || p->taper_i_ma >= p->charge_i_ma) {
        return PROFILE_ERR_TAPER;
    }
    if (p->precharge_below_mv >= p->charge_v_mv || p->precharge_i_ma == 0u
        || p->precharge_i_ma >= p->charge_i_ma) {
        return PROFILE_ERR_PRECHARGE;
    }
    if (p->discharge_cutoff_mv < l->discharge_cutoff_min_mv
        || p->discharge_cutoff_mv >= p->charge_v_mv) {
        return PROFILE_ERR_CUTOFF;
    }
    if (p->discharge_i_ma == 0u || p->discharge_i_ma > l->i_profile_max_ma) {
        return PROFILE_ERR_DISCHARGE_I;
    }
    if (p->storage_v_mv != 0u) {
        if (p->storage_v_mv <= p->discharge_cutoff_mv || p->storage_v_mv > p->charge_v_mv
            || p->storage_i_ma == 0u || p->storage_i_ma > l->i_profile_max_ma) {
            return PROFILE_ERR_STORAGE;
        }
    }
    if (p->reject_below_mv == 0u || p->reject_below_mv > p->precharge_below_mv
        || p->reject_above_mv <= p->charge_v_mv || p->reject_above_mv > l->v_max_mv
        || p->dcir_pulse_ma == 0u || p->dcir_pulse_ma > l->i_profile_max_ma
        || p->dcir_pulse_ms == 0u || p->max_dcir_mohm == 0u) {
        return PROFILE_ERR_INSPECT;
    }
    if (p->charge_temp_min_dc >= p->charge_temp_max_dc
        || p->charge_temp_max_dc > l->cell_temp_max_dc) {
        return PROFILE_ERR_TEMP_WINDOW;
    }
    if (p->max_step_ms == 0u) {
        return PROFILE_ERR_TIMEOUT;
    }
    if (p->grade_a_min_mah < p->grade_b_min_mah) {
        return PROFILE_ERR_GRADE;
    }
    return PROFILE_OK;
}

const char *profile_err_name(profile_err_t err)
{
    switch (err) {
    case PROFILE_OK:                return "ok";
    case PROFILE_ERR_CHARGE_V:      return "charge-voltage";
    case PROFILE_ERR_CHARGE_I:      return "charge-current";
    case PROFILE_ERR_TAPER:         return "taper";
    case PROFILE_ERR_PRECHARGE:     return "precharge";
    case PROFILE_ERR_CUTOFF:        return "discharge-cutoff";
    case PROFILE_ERR_DISCHARGE_I:   return "discharge-current";
    case PROFILE_ERR_STORAGE:       return "storage";
    case PROFILE_ERR_INSPECT:       return "inspect";
    case PROFILE_ERR_TEMP_WINDOW:   return "temperature-window";
    case PROFILE_ERR_TIMEOUT:       return "timeout";
    case PROFILE_ERR_GRADE:         return "grade";
    default:                        return "unknown";
    }
}
