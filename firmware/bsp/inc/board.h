/*
 * board.h - board support for the dev board (NUCLEO-H743ZI2) and, later, the
 * cycler PCB. Everything HAL-specific lives under bsp/. The app layer never
 * includes HAL headers.
 *
 * [PROJECT] The pin map below is for the NUCLEO-H743ZI2. Replace it with the
 * cycler PCB pin map once the KiCad MCU sheet is done (hardware/kicad/).
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

/* Nucleo-H743ZI2: LD1 green PB0, LD3 red PB14, B1 user button PC13 (active high),
 * ST-LINK virtual COM port = USART3 on PD8 (TX) / PD9 (RX). */

void     board_init(void);        /* HAL, clocks, GPIO, UART, watchdog */
uint32_t board_millis(void);
void     board_watchdog_kick(void);

void     board_led_run(bool on);    /* LD1 green: a test is running   */
void     board_led_fault(bool on);  /* LD3 red:   a channel is faulted */
bool     board_button_pressed(void);

/* printf-style logging over the ST-LINK VCP (115200 8N1). Integers only; no %f. */
void     board_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif /* BOARD_H */
