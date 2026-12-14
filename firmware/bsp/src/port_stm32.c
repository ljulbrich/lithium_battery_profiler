/*
 * port_stm32.c - hardware implementation of ports.h.
 *
 * STATUS: STUB. Nothing here drives a power stage yet. port_read() reports
 * "unavailable", so any channel that is started goes straight to FAULT and
 * stays OFF. That is the intended fail-safe until the real drivers exist.
 *
 * TODO (in this order, each with host tests where the logic is portable):
 *   1. Channel enable GPIOs (CHn_EN, CHn_FAULT_N, CHn_FAULT_CLR) - these make
 *      port_force_off() real. Do this first.
 *   2. SPI + external ADC driver -> v_mv, i_ma, temperatures.
 *   3. SPI + external DAC driver -> CC/CV setpoints for port_apply().
 *   4. Sensor sanity checks in port_read() (stale data, out-of-range -> false).
 * Pin assignments come from the KiCad MCU sheet; document them in board.h.
 */
#include "ports.h"

#include "board.h"

bool port_read(uint8_t channel, measurement_t *m)
{
    (void)channel;
    (void)m;
    return false;   /* no sensor path yet */
}

void port_apply(uint8_t channel, const power_cmd_t *cmd)
{
    (void)channel;
    (void)cmd;
    /* TODO: program the DAC and raise CHn_EN. Never raise EN before the DAC is set. */
}

void port_force_off(uint8_t channel)
{
    (void)channel;
    /* TODO: drive CHn_EN low directly. This must not depend on SPI or the DAC. */
}

uint32_t port_millis(void)
{
    return board_millis();
}
