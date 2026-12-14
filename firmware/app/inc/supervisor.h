/*
 * supervisor.h - runs all channels: read, step the state machine, apply.
 */
#ifndef SUPERVISOR_H
#define SUPERVISOR_H

#include "cycler_sm.h"

#define SUPERVISOR_TICK_MS 100u

typedef struct {
    cycler_t channel[CYCLER_NUM_CHANNELS];
    bool     profile_ok;
} supervisor_t;

/* Validates the profile. If invalid, profile_ok is false and no channel can start. */
profile_err_t supervisor_init(supervisor_t *s, const profile_t *profile, const safety_limits_t *limits);

bool supervisor_start(supervisor_t *s, uint8_t channel, uint32_t now_ms);

/* Call every SUPERVISOR_TICK_MS. Forces every non-testing channel OFF. */
void supervisor_tick(supervisor_t *s, uint32_t now_ms);

bool supervisor_any_running(const supervisor_t *s);
bool supervisor_any_fault(const supervisor_t *s);

#endif /* SUPERVISOR_H */
