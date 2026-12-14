#include "coulomb.h"

#define UC_PER_MAH 3600000LL
#define NJ_PER_MWH 3600000000LL

void coulomb_reset(coulomb_t *c)
{
    c->charge_in_uc  = 0;
    c->charge_out_uc = 0;
    c->energy_in_nj  = 0;
    c->energy_out_nj = 0;
    c->last_i_ma     = 0;
    c->last_v_mv     = 0;
    c->last_ms       = 0;
    c->gap_count     = 0;
    c->primed        = false;
}

void coulomb_update(coulomb_t *c, int32_t i_ma, int32_t v_mv, uint32_t now_ms)
{
    if (c->primed) {
        const uint32_t dt_ms = now_ms - c->last_ms; /* wrap-safe */

        if (dt_ms > COULOMB_MAX_DT_MS) {
            c->gap_count++;
        } else if (dt_ms > 0u) {
            const int64_t i_sum = (int64_t)c->last_i_ma + (int64_t)i_ma;          /* mA, x2 */
            const int64_t p_sum = (int64_t)c->last_v_mv * c->last_i_ma
                                + (int64_t)v_mv * i_ma;                           /* uW, x2 */
            const int64_t d_uc  = (i_sum * (int64_t)dt_ms) / 2;                   /* uC */
            const int64_t d_nj  = (p_sum * (int64_t)dt_ms) / 2;                   /* nJ */

            if (d_uc >= 0) {
                c->charge_in_uc += d_uc;
                c->energy_in_nj += (d_nj >= 0) ? d_nj : -d_nj;
            } else {
                c->charge_out_uc += -d_uc;
                c->energy_out_nj += (d_nj >= 0) ? d_nj : -d_nj;
            }
        }
    }

    c->last_i_ma = i_ma;
    c->last_v_mv = v_mv;
    c->last_ms   = now_ms;
    c->primed    = true;
}

uint32_t coulomb_out_mah(const coulomb_t *c)
{
    return (uint32_t)((c->charge_out_uc + UC_PER_MAH / 2) / UC_PER_MAH);
}

uint32_t coulomb_in_mah(const coulomb_t *c)
{
    return (uint32_t)((c->charge_in_uc + UC_PER_MAH / 2) / UC_PER_MAH);
}

uint32_t coulomb_out_mwh(const coulomb_t *c)
{
    return (uint32_t)((c->energy_out_nj + NJ_PER_MWH / 2) / NJ_PER_MWH);
}

uint32_t coulomb_nominal_mv(const coulomb_t *c)
{
    if (c->charge_out_uc <= 0) {
        return 0u;
    }
    return (uint32_t)(c->energy_out_nj / c->charge_out_uc);
}
