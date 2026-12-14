#include "safety.h"

static int32_t abs32(int32_t x)
{
    return (x < 0) ? -x : x;
}

void safety_limits_default(safety_limits_t *limits)
{
    limits->v_max_mv                = 4250;  /* hardware OV trip is ~4300 mV */
    limits->v_min_discharge_mv      = 2500;  /* hardware UV trip is ~2000 mV */
    limits->i_fault_ma              = 2200;  /* 1.5 A continuous, 2 A pulse, +10 % */
    limits->i_off_max_ma            = 25;
    limits->cell_temp_max_dc        = 600;   /* 60.0 C */
    limits->sink_temp_max_dc        = 850;   /* 85.0 C */
    limits->charge_v_max_mv         = 4200;
    limits->discharge_cutoff_min_mv = 2750;
    limits->i_profile_max_ma        = 1500;
}

fault_t safety_check(const safety_limits_t *limits, const measurement_t *m,
                     power_mode_t mode, bool settling)
{
    if (m->hw_fault) {
        return FAULT_HW_TRIP;
    }
    if (!m->cell_present) {
        return FAULT_CELL_REMOVED;
    }
    if (m->v_mv > (int32_t)limits->v_max_mv) {
        return FAULT_OVERVOLTAGE;
    }
    if (mode == POWER_DISCHARGE && m->v_mv < (int32_t)limits->v_min_discharge_mv) {
        return FAULT_UNDERVOLTAGE;
    }
    if (abs32(m->i_ma) > (int32_t)limits->i_fault_ma) {
        return FAULT_OVERCURRENT;
    }
    if (mode == POWER_OFF && !settling && abs32(m->i_ma) > (int32_t)limits->i_off_max_ma) {
        return FAULT_LEAKAGE_WHILE_OFF;
    }
    if (m->cell_temp_dc > limits->cell_temp_max_dc) {
        return FAULT_OVERTEMP_CELL;
    }
    if (m->sink_temp_dc > limits->sink_temp_max_dc) {
        return FAULT_OVERTEMP_SINK;
    }
    return FAULT_NONE;
}

const char *fault_name(fault_t fault)
{
    switch (fault) {
    case FAULT_NONE:               return "none";
    case FAULT_OVERVOLTAGE:        return "overvoltage";
    case FAULT_UNDERVOLTAGE:       return "undervoltage";
    case FAULT_OVERCURRENT:        return "overcurrent";
    case FAULT_LEAKAGE_WHILE_OFF:  return "leakage-while-off";
    case FAULT_OVERTEMP_CELL:      return "overtemp-cell";
    case FAULT_OVERTEMP_SINK:      return "overtemp-sink";
    case FAULT_CHARGE_TEMP_WINDOW: return "charge-temp-window";
    case FAULT_HW_TRIP:            return "hardware-trip";
    case FAULT_NO_MEASUREMENT:     return "no-measurement";
    case FAULT_CELL_REMOVED:       return "cell-removed";
    case FAULT_TIMEOUT:            return "timeout";
    case FAULT_BAD_PROFILE:        return "bad-profile";
    default:                       return "unknown";
    }
}
