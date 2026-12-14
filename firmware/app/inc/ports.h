/*
 * ports.h - the only way the app layer touches hardware.
 *
 * Implemented by bsp/src/port_stm32.c on the target and by fakes in tests/.
 * Keep this interface small. Everything behind it is hardware-specific.
 *
 * Fail-safe rules every implementation must follow:
 *   - port_read() returns false if ANY part of the measurement is unavailable
 *     or stale. The supervisor then forces the channel OFF.
 *   - port_force_off() must always succeed and must not depend on SPI/DAC state:
 *     it drives the channel enable line low directly.
 */
#ifndef PORTS_H
#define PORTS_H

#include <stdbool.h>
#include <stdint.h>

#include "cycler_types.h"

bool     port_read(uint8_t channel, measurement_t *m);
void     port_apply(uint8_t channel, const power_cmd_t *cmd);
void     port_force_off(uint8_t channel);
uint32_t port_millis(void);

#endif /* PORTS_H */
