#include "supervisor.h"

#include <stddef.h>

#include "ports.h"

profile_err_t supervisor_init(supervisor_t *s, const profile_t *profile, const safety_limits_t *limits)
{
    const profile_err_t err = profile_validate(profile, limits);

    for (uint8_t ch = 0; ch < CYCLER_NUM_CHANNELS; ch++) {
        cycler_init(&s->channel[ch], profile, limits);
        port_force_off(ch);
    }
    s->profile_ok = (err == PROFILE_OK);
    return err;
}

bool supervisor_start(supervisor_t *s, uint8_t channel, uint32_t now_ms)
{
    if (!s->profile_ok || channel >= CYCLER_NUM_CHANNELS) {
        return false;
    }
    return cycler_start(&s->channel[channel], now_ms);
}

void supervisor_tick(supervisor_t *s, uint32_t now_ms)
{
    for (uint8_t ch = 0; ch < CYCLER_NUM_CHANNELS; ch++) {
        measurement_t m;
        power_cmd_t   cmd;
        const bool    ok = port_read(ch, &m);

        cycler_step(&s->channel[ch], ok ? &m : NULL, now_ms, &cmd);

        if (cmd.mode == POWER_OFF) {
            port_force_off(ch);
        } else {
            port_apply(ch, &cmd);
        }
    }
}

bool supervisor_any_running(const supervisor_t *s)
{
    for (uint8_t ch = 0; ch < CYCLER_NUM_CHANNELS; ch++) {
        if (cycler_is_running(&s->channel[ch])) {
            return true;
        }
    }
    return false;
}

bool supervisor_any_fault(const supervisor_t *s)
{
    for (uint8_t ch = 0; ch < CYCLER_NUM_CHANNELS; ch++) {
        if (s->channel[ch].state == CS_FAULT) {
            return true;
        }
    }
    return false;
}
