/*
 * main.c - boot, then run the supervisor every SUPERVISOR_TICK_MS.
 *
 * Dev-board behaviour: press B1 to start channel 0. While the port layer is a
 * stub the channel faults immediately and stays OFF (red LED) - by design.
 */
#include "board.h"
#include "profile.h"
#include "safety.h"
#include "supervisor.h"

static supervisor_t g_sup;

int main(void)
{
    safety_limits_t limits;
    profile_t       profile;
    bool            button_prev = false;

    board_init();
    board_log("\r\nlithium-cycler fw boot\r\n");

    safety_limits_default(&limits);
    profile_liion_default(&profile);

    const profile_err_t perr = supervisor_init(&g_sup, &profile, &limits);
    if (perr != PROFILE_OK) {
        board_log("profile invalid: %s - channels locked out\r\n", profile_err_name(perr));
    }

    uint32_t next_tick = board_millis();

    for (;;) {
        board_watchdog_kick();

        const uint32_t now = board_millis();
        if ((int32_t)(now - next_tick) < 0) {
            continue;
        }
        next_tick += SUPERVISOR_TICK_MS;

        const bool button = board_button_pressed();
        if (button && !button_prev) {
            const bool started = supervisor_start(&g_sup, 0, now);
            board_log("ch0 start %s\r\n", started ? "ok" : "refused");
        }
        button_prev = button;

        supervisor_tick(&g_sup, now);

        board_led_run(supervisor_any_running(&g_sup));
        board_led_fault(supervisor_any_fault(&g_sup));

        static cycler_state_t last_state = CS_IDLE;
        if (g_sup.channel[0].state != last_state) {
            last_state = g_sup.channel[0].state;
            board_log("ch0 %s", cycler_state_name(last_state));
            if (last_state == CS_FAULT) {
                board_log(" (%s)", fault_name(g_sup.channel[0].result.fault));
            }
            board_log("\r\n");
        }
    }
}
