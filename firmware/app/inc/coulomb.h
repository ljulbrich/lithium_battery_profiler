/*
 * coulomb.h - integer coulomb / energy counter (trapezoidal integration).
 *
 *   mA * ms  = uC     (1 mAh = 3 600 000 uC)
 *   mV * mA  = uW,  uW * ms = nJ   (1 mWh = 3 600 000 000 nJ)
 *   nJ / uC  = mV     (so nominal voltage = energy_out / charge_out)
 */
#ifndef COULOMB_H
#define COULOMB_H

#include <stdbool.h>
#include <stdint.h>

/* Samples further apart than this are not integrated (counted as gaps). */
#define COULOMB_MAX_DT_MS 2000u

typedef struct {
    int64_t  charge_in_uc;
    int64_t  charge_out_uc;
    int64_t  energy_in_nj;
    int64_t  energy_out_nj;
    int32_t  last_i_ma;
    int32_t  last_v_mv;
    uint32_t last_ms;
    uint32_t gap_count;
    bool     primed;
} coulomb_t;

void coulomb_reset(coulomb_t *c);
void coulomb_update(coulomb_t *c, int32_t i_ma, int32_t v_mv, uint32_t now_ms);

uint32_t coulomb_out_mah(const coulomb_t *c);
uint32_t coulomb_in_mah(const coulomb_t *c);
uint32_t coulomb_out_mwh(const coulomb_t *c);
/* Average discharge voltage (energy_out / charge_out), 0 if nothing discharged. */
uint32_t coulomb_nominal_mv(const coulomb_t *c);

#endif /* COULOMB_H */
