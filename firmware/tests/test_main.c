/*
 * Host unit tests for the portable app layer. No hardware, no HAL.
 *
 * Test names start with the requirement they verify (docs/requirements.md).
 * Run:  cmake --preset host && cmake --build --preset host && ctest --preset host
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "coulomb.h"
#include "cycler_sm.h"
#include "ports.h"
#include "profile.h"
#include "safety.h"
#include "supervisor.h"

static int g_failures;
static int g_checks;

#define CHECK(cond)                                                          \
    do {                                                                     \
        g_checks++;                                                          \
        if (!(cond)) {                                                       \
            g_failures++;                                                    \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
        }                                                                    \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                \
    do {                                                                     \
        const double a_ = (double)(a), b_ = (double)(b), t_ = (double)(tol); \
        g_checks++;                                                          \
        if (a_ < b_ - t_ || a_ > b_ + t_) {                                  \
            g_failures++;                                                    \
            printf("    FAIL %s:%d: %s = %g, expected %g +/- %g\n",          \
                   __FILE__, __LINE__, #a, a_, b_, t_);                      \
        }                                                                    \
    } while (0)

#define RUN(test)                                                            \
    do {                                                                     \
        const int before_ = g_failures;                                      \
        test();                                                              \
        printf("%s  %s\n", (g_failures == before_) ? "PASS" : "FAIL", #test);\
    } while (0)

/* ------------------------------------------------------------------------ */
/* Fake cell: simple OCV curve + series resistance. Deterministic.           */
/* ------------------------------------------------------------------------ */

typedef struct {
    double cap_mah;
    double soc;        /* 0..1 */
    double r_ohm;
    double leak_ma;    /* internal short: drains the cell, NOT seen by the current sensor */
    int16_t temp_dc;
    double out_mah;    /* ground truth: total discharged while commanded to discharge */
    double max_v_mv;   /* highest terminal voltage seen */
} sim_cell_t;

static double ocv_mv(double soc)
{
    static const double s[] = {0.0, 0.05, 0.1, 0.2, 0.5, 0.8, 0.9, 1.0};
    static const double v[] = {3000, 3300, 3550, 3650, 3800, 4000, 4100, 4200};
    const int n = (int)(sizeof(s) / sizeof(s[0]));
    if (soc <= 0.0) return v[0];
    if (soc >= 1.0) return v[n - 1];
    for (int i = 1; i < n; i++) {
        if (soc <= s[i]) {
            const double f = (soc - s[i - 1]) / (s[i] - s[i - 1]);
            return v[i - 1] + f * (v[i] - v[i - 1]);
        }
    }
    return v[n - 1];
}

static double sim_current_ma(const sim_cell_t *c, const power_cmd_t *cmd)
{
    const double ocv = ocv_mv(c->soc);
    switch (cmd->mode) {
    case POWER_CHARGE: {
        double i = cmd->i_ma;
        if (ocv + i * c->r_ohm > cmd->v_limit_mv) {
            i = (cmd->v_limit_mv - ocv) / c->r_ohm;
            if (i < 0.0) i = 0.0;
        }
        if (c->soc >= 1.0) i = 0.0;
        return i;
    }
    case POWER_DISCHARGE:
        return (c->soc <= 0.0) ? 0.0 : -(double)cmd->i_ma;
    default:
        return 0.0;
    }
}

static void sim_measure(sim_cell_t *c, const power_cmd_t *cmd, measurement_t *m)
{
    const double i = sim_current_ma(c, cmd);
    const double v = ocv_mv(c->soc) + i * c->r_ohm;
    m->v_mv         = (int32_t)(v + 0.5);
    m->i_ma         = (int32_t)(i + (i >= 0 ? 0.5 : -0.5));
    m->cell_temp_dc = c->temp_dc;
    m->sink_temp_dc = 300;
    m->cell_present = true;
    m->hw_fault     = false;
    if (v > c->max_v_mv) c->max_v_mv = v;
}

static void sim_advance(sim_cell_t *c, const power_cmd_t *cmd, uint32_t dt_ms)
{
    const double i = sim_current_ma(c, cmd);
    const double dmah = i * (double)dt_ms / 1000.0 / 3600.0;
    c->soc += dmah / c->cap_mah;
    c->soc -= c->leak_ma * (double)dt_ms / 1000.0 / 3600.0 / c->cap_mah;
    if (c->soc < 0.0) c->soc = 0.0;
    if (c->soc > 1.0) c->soc = 1.0;
    if (cmd->mode == POWER_DISCHARGE && i < 0.0) c->out_mah += -dmah;
}

static void sim_init(sim_cell_t *c, double soc)
{
    memset(c, 0, sizeof(*c));
    c->cap_mah = 1000.0;
    c->soc     = soc;
    c->r_ohm   = 0.1;
    c->temp_dc = 250;
}

/* A test profile with short rests so full cycles simulate quickly. */
static void test_profile(profile_t *p)
{
    profile_liion_default(p);
    p->rest_ms         = 60u * 1000u;
    p->inspect_rest_ms = 60u * 1000u;
    p->taper_hold_ms   = 30u * 1000u;
    p->grade_a_min_mah = 900;
    p->grade_b_min_mah = 500;
}

/* Run one channel against the fake cell until it stops or `max_ticks` pass. */
typedef struct {
    unsigned visited;           /* bit per cycler_state_t */
    uint16_t max_v_limit_mv;    /* highest CV setpoint ever commanded */
    int      charged_while_inspecting;
    uint32_t ticks;
} run_stats_t;

static run_stats_t run_cycle(cycler_t *c, sim_cell_t *cell, uint32_t max_ticks)
{
    run_stats_t st;
    power_cmd_t cmd = {POWER_OFF, 0, 0};
    uint32_t now = 1000;

    memset(&st, 0, sizeof(st));
    CHECK(cycler_start(c, now));

    for (uint32_t t = 0; t < max_ticks; t++) {
        measurement_t m;
        sim_measure(cell, &cmd, &m);
        st.visited |= 1u << c->state;         /* state before the step */
        cycler_step(c, &m, now, &cmd);

        st.visited |= 1u << c->state;
        if (cmd.mode == POWER_CHARGE && cmd.v_limit_mv > st.max_v_limit_mv) {
            st.max_v_limit_mv = cmd.v_limit_mv;
        }
        if (cmd.mode == POWER_CHARGE
            && (c->state == CS_INSPECT_OCV || c->state == CS_INSPECT_REST
                || c->state == CS_INSPECT_DCIR)) {
            st.charged_while_inspecting++;
        }
        sim_advance(cell, &cmd, SUPERVISOR_TICK_MS);
        now += SUPERVISOR_TICK_MS;
        st.ticks++;

        if (!cycler_is_running(c)) break;
    }
    return st;
}

/* ------------------------------------------------------------------------ */
/* MEAS: coulomb counter                                                     */
/* ------------------------------------------------------------------------ */

static void test_MEAS_003_coulomb_constant_current(void)
{
    coulomb_t c;
    coulomb_reset(&c);
    for (uint32_t t = 0; t <= 3600u * 1000u; t += 100u) {
        coulomb_update(&c, -1000, 3700, t);       /* 1 A out for 1 h at 3.7 V */
    }
    CHECK_NEAR(coulomb_out_mah(&c), 1000, 1);
    CHECK_NEAR(coulomb_out_mwh(&c), 3700, 4);
    CHECK_NEAR(coulomb_nominal_mv(&c), 3700, 1);
    CHECK(coulomb_in_mah(&c) == 0u);
}

static void test_MEAS_004_coulomb_gap_not_integrated(void)
{
    coulomb_t c;
    coulomb_reset(&c);
    coulomb_update(&c, -1000, 3700, 0);
    coulomb_update(&c, -1000, 3700, 100);
    coulomb_update(&c, -1000, 3700, 100u + COULOMB_MAX_DT_MS + 1u); /* missed samples */
    CHECK(c.gap_count == 1u);
    CHECK(c.charge_out_uc == 100000);   /* only the first 100 ms counted */
}

static void test_MEAS_004_coulomb_millis_wraparound(void)
{
    coulomb_t c;
    coulomb_reset(&c);
    coulomb_update(&c, -1000, 3700, 0xFFFFFFF0u);
    coulomb_update(&c, -1000, 3700, 0x00000008u);   /* 24 ms later, across the wrap */
    CHECK(c.gap_count == 0u);
    CHECK(c.charge_out_uc == 24000);
}

/* ------------------------------------------------------------------------ */
/* SAF: limits and profile validation                                        */
/* ------------------------------------------------------------------------ */

static measurement_t good_m(void)
{
    measurement_t m = {3700, 0, 250, 300, true, false};
    return m;
}

static void test_SAF_006_firmware_limits_are_tighter_than_hardware(void)
{
    safety_limits_t l;
    safety_limits_default(&l);
    CHECK(l.v_max_mv < 4300);               /* hardware OV trip ~4300 mV */
    CHECK(l.v_min_discharge_mv > 2000);     /* hardware UV trip ~2000 mV */
    CHECK(l.charge_v_max_mv <= 4200);
}

static void test_SAF_safety_check_faults(void)
{
    safety_limits_t l;
    measurement_t m;
    safety_limits_default(&l);

    m = good_m();                                  CHECK(safety_check(&l, &m, POWER_OFF, false) == FAULT_NONE);
    m = good_m(); m.v_mv = 4300;                   CHECK(safety_check(&l, &m, POWER_CHARGE, false) == FAULT_OVERVOLTAGE);
    m = good_m(); m.v_mv = 2400;                   CHECK(safety_check(&l, &m, POWER_DISCHARGE, false) == FAULT_UNDERVOLTAGE);
    m = good_m(); m.v_mv = 2400;                   CHECK(safety_check(&l, &m, POWER_CHARGE, false) == FAULT_NONE); /* low V is normal while precharging */
    m = good_m(); m.i_ma = -2500;                  CHECK(safety_check(&l, &m, POWER_DISCHARGE, false) == FAULT_OVERCURRENT);
    m = good_m(); m.i_ma = 100;                    CHECK(safety_check(&l, &m, POWER_OFF, false) == FAULT_LEAKAGE_WHILE_OFF);
    m = good_m(); m.i_ma = 100;                    CHECK(safety_check(&l, &m, POWER_OFF, true) == FAULT_NONE);     /* settling */
    m = good_m(); m.cell_temp_dc = 650;            CHECK(safety_check(&l, &m, POWER_OFF, false) == FAULT_OVERTEMP_CELL);
    m = good_m(); m.sink_temp_dc = 900;            CHECK(safety_check(&l, &m, POWER_OFF, false) == FAULT_OVERTEMP_SINK);
    m = good_m(); m.cell_present = false;          CHECK(safety_check(&l, &m, POWER_OFF, false) == FAULT_CELL_REMOVED);
    m = good_m(); m.hw_fault = true;               CHECK(safety_check(&l, &m, POWER_OFF, false) == FAULT_HW_TRIP);
}

static void test_SAF_008_profile_validation(void)
{
    safety_limits_t l;
    profile_t p;
    safety_limits_default(&l);

    profile_liion_default(&p);
    CHECK(profile_validate(&p, &l) == PROFILE_OK);

    profile_liion_default(&p); p.charge_v_mv = 4300;
    CHECK(profile_validate(&p, &l) == PROFILE_ERR_CHARGE_V);

    profile_liion_default(&p); p.charge_i_ma = 3000;
    CHECK(profile_validate(&p, &l) == PROFILE_ERR_CHARGE_I);

    profile_liion_default(&p); p.discharge_cutoff_mv = 2500;
    CHECK(profile_validate(&p, &l) == PROFILE_ERR_CUTOFF);

    profile_liion_default(&p); p.discharge_i_ma = 0;
    CHECK(profile_validate(&p, &l) == PROFILE_ERR_DISCHARGE_I);

    profile_liion_default(&p); p.taper_i_ma = p.charge_i_ma;
    CHECK(profile_validate(&p, &l) == PROFILE_ERR_TAPER);

    profile_liion_default(&p); p.charge_temp_max_dc = 700;
    CHECK(profile_validate(&p, &l) == PROFILE_ERR_TEMP_WINDOW);
}

/* ------------------------------------------------------------------------ */
/* State machine                                                             */
/* ------------------------------------------------------------------------ */

static void test_SAF_008_invalid_profile_never_starts(void)
{
    safety_limits_t l; profile_t p; cycler_t c;
    safety_limits_default(&l);
    profile_liion_default(&p);
    p.charge_v_mv = 4400;
    cycler_init(&c, &p, &l);
    CHECK(!cycler_start(&c, 0));
    CHECK(c.state == CS_IDLE);
}

static void test_SAF_011_deeply_discharged_cell_is_rejected_not_charged(void)
{
    safety_limits_t l; profile_t p; cycler_t c; sim_cell_t cell;
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    sim_init(&cell, 0.0);
    cell.soc = 0.0;                      /* 3.0 V */
    /* force a 1.5 V cell: model it by a measurement override instead of the curve */
    {
        power_cmd_t cmd; measurement_t m = {1500, 0, 250, 300, true, false};
        CHECK(cycler_start(&c, 0));
        cycler_step(&c, &m, 100, &cmd);
        CHECK(c.state == CS_REJECTED);
        CHECK(c.result.reject_reason == REJECT_LOW_VOLTAGE);
        CHECK(cmd.mode == POWER_OFF);
        cycler_step(&c, &m, 200, &cmd);
        CHECK(cmd.mode == POWER_OFF);    /* stays off */
    }
}

static void test_SAF_011_low_cell_is_precharged_before_cc(void)
{
    safety_limits_t l; profile_t p; cycler_t c; sim_cell_t cell; run_stats_t st;
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    sim_init(&cell, 0.02);               /* ~3.15 V at rest: above reject, ... */
    p.precharge_below_mv = 3300;         /* ... but below this, so precharge is needed */
    cycler_init(&c, &p, &l);
    st = run_cycle(&c, &cell, 2000000);
    CHECK(st.visited & (1u << CS_PRECHARGE));
    CHECK(st.visited & (1u << CS_CHARGE_CC));
    CHECK(c.state == CS_DONE);
    CHECK(!c.result.dcir_valid);         /* DCIR is skipped for low cells */
}

static void test_SYS_005_self_discharging_cell_is_rejected(void)
{
    safety_limits_t l; profile_t p; cycler_t c; sim_cell_t cell; run_stats_t st;
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    sim_init(&cell, 0.4);
    cell.leak_ma = 300.0;                /* hard internal short */
    p.inspect_rest_ms = 10u * 60u * 1000u;
    p.max_drift_mv    = 15;
    cycler_init(&c, &p, &l);
    st = run_cycle(&c, &cell, 100000);
    CHECK(c.state == CS_REJECTED);
    CHECK(c.result.reject_reason == REJECT_SELF_DISCHARGE);
    CHECK(st.charged_while_inspecting == 0);
}

static void test_SYS_005_high_resistance_cell_is_rejected(void)
{
    safety_limits_t l; profile_t p; cycler_t c; sim_cell_t cell; run_stats_t st;
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    sim_init(&cell, 0.4);
    cell.r_ohm = 0.8;                    /* 800 mOhm */
    st = run_cycle(&c, &cell, 100000);
    CHECK(c.state == CS_REJECTED);
    CHECK(c.result.reject_reason == REJECT_HIGH_DCIR);
    CHECK(c.result.dcir_valid);
    CHECK_NEAR(c.result.dcir_mohm, 800, 40);
    CHECK(st.visited & (1u << CS_INSPECT_DCIR));
}

static void test_SAF_007_missing_measurement_faults_and_turns_off(void)
{
    safety_limits_t l; profile_t p; cycler_t c; power_cmd_t cmd;
    measurement_t m = good_m();
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    CHECK(cycler_start(&c, 0));
    cycler_step(&c, &m, 100, &cmd);
    CHECK(cycler_is_running(&c));
    cycler_step(&c, NULL, 200, &cmd);
    CHECK(c.state == CS_FAULT);
    CHECK(c.result.fault == FAULT_NO_MEASUREMENT);
    CHECK(cmd.mode == POWER_OFF);
}

static void test_SAF_010_faults_latch_until_cleared(void)
{
    safety_limits_t l; profile_t p; cycler_t c; power_cmd_t cmd;
    measurement_t m = good_m();
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    CHECK(cycler_start(&c, 0));
    m.v_mv = 4300;                                  /* overvoltage */
    cycler_step(&c, &m, 100, &cmd);
    CHECK(c.state == CS_FAULT);
    CHECK(c.result.fault == FAULT_OVERVOLTAGE);

    m = good_m();                                   /* problem goes away */
    for (uint32_t t = 200; t < 5000; t += 100) {
        cycler_step(&c, &m, t, &cmd);
        CHECK(c.state == CS_FAULT);
        CHECK(cmd.mode == POWER_OFF);
    }
    cycler_clear(&c);
    CHECK(c.state == CS_IDLE);
}

static void test_SAF_009_charge_outside_temperature_window_faults(void)
{
    safety_limits_t l; profile_t p; cycler_t c; sim_cell_t cell;
    power_cmd_t cmd = {POWER_OFF, 0, 0};
    uint32_t now = 1000;
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    sim_init(&cell, 0.4);
    CHECK(cycler_start(&c, now));
    for (int t = 0; t < 100000 && c.state != CS_CHARGE_CC; t++) {
        measurement_t m;
        sim_measure(&cell, &cmd, &m);
        cycler_step(&c, &m, now, &cmd);
        sim_advance(&cell, &cmd, SUPERVISOR_TICK_MS);
        now += SUPERVISOR_TICK_MS;
    }
    CHECK(c.state == CS_CHARGE_CC);
    cell.temp_dc = 500;                              /* 50 C: above the 45 C charge window */
    {
        measurement_t m;
        sim_measure(&cell, &cmd, &m);
        cycler_step(&c, &m, now, &cmd);
    }
    CHECK(c.state == CS_FAULT);
    CHECK(c.result.fault == FAULT_CHARGE_TEMP_WINDOW);
    CHECK(cmd.mode == POWER_OFF);
}

static void test_SYS_004_full_cycle_logs_capacity_and_voltages(void)
{
    safety_limits_t l; profile_t p; cycler_t c; sim_cell_t cell; run_stats_t st;
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    sim_init(&cell, 0.4);
    st = run_cycle(&c, &cell, 400000);

    CHECK(c.state == CS_DONE);
    CHECK(c.result.grade == GRADE_A);
    CHECK(c.result.dcir_valid);
    CHECK_NEAR(c.result.dcir_mohm, 100, 10);
    CHECK_NEAR(c.result.ocv_mv, 3750, 10);

    /* capacity from the coulomb counter vs the simulator's ground truth */
    CHECK_NEAR(c.result.capacity_mah, cell.out_mah, 2.0 + cell.out_mah * 0.002);
    CHECK_NEAR(c.result.capacity_mah, 985, 25);

    /* nominal voltage = energy / charge, somewhere sensible for Li-ion */
    CHECK(c.result.nominal_mv > 3400 && c.result.nominal_mv < 3900);
    CHECK(c.result.end_v_mv <= p.discharge_cutoff_mv);
    CHECK(c.result.charge_cut_mv >= 4150 && c.result.charge_cut_mv <= 4200);
    CHECK(c.result.charge_i_ma == p.charge_i_ma);
    CHECK(c.result.discharge_i_ma == p.discharge_i_ma);

    /* every stage ran, in a plausible order */
    CHECK(st.visited & (1u << CS_INSPECT_OCV));
    CHECK(st.visited & (1u << CS_CHARGE_CC));
    CHECK(st.visited & (1u << CS_CHARGE_CV));
    CHECK(st.visited & (1u << CS_DISCHARGE));
    CHECK(st.visited & (1u << CS_STORAGE));
}

static void test_SYS_002_full_cycle_never_exceeds_charge_voltage(void)
{
    safety_limits_t l; profile_t p; cycler_t c; sim_cell_t cell; run_stats_t st;
    safety_limits_default(&l); test_profile(&p); cycler_init(&c, &p, &l);
    sim_init(&cell, 0.4);
    st = run_cycle(&c, &cell, 400000);
    CHECK(c.state == CS_DONE);
    CHECK(st.max_v_limit_mv <= 4200);
    CHECK(cell.max_v_mv <= 4201.0);
    CHECK(st.charged_while_inspecting == 0);
}

/* ------------------------------------------------------------------------ */
/* Supervisor with fake ports                                                */
/* ------------------------------------------------------------------------ */

static measurement_t fake_m[CYCLER_NUM_CHANNELS];
static bool          fake_ok[CYCLER_NUM_CHANNELS];
static int           fake_off_calls[CYCLER_NUM_CHANNELS];
static power_cmd_t   fake_applied[CYCLER_NUM_CHANNELS];

bool port_read(uint8_t ch, measurement_t *m)
{
    if (!fake_ok[ch]) return false;
    *m = fake_m[ch];
    return true;
}
void port_apply(uint8_t ch, const power_cmd_t *cmd) { fake_applied[ch] = *cmd; }
void port_force_off(uint8_t ch)
{
    fake_off_calls[ch]++;
    fake_applied[ch].mode = POWER_OFF;
}
uint32_t port_millis(void) { return 0; }

static void fake_reset(void)
{
    memset(fake_off_calls, 0, sizeof(fake_off_calls));
    memset(fake_applied, 0, sizeof(fake_applied));
    for (int i = 0; i < (int)CYCLER_NUM_CHANNELS; i++) {
        fake_m[i]  = good_m();
        fake_ok[i] = true;
    }
}

static void test_SAF_005_supervisor_forces_idle_channels_off(void)
{
    supervisor_t s; safety_limits_t l; profile_t p;
    safety_limits_default(&l); test_profile(&p); fake_reset();
    CHECK(supervisor_init(&s, &p, &l) == PROFILE_OK);
    for (uint8_t ch = 0; ch < CYCLER_NUM_CHANNELS; ch++) {
        CHECK(fake_off_calls[ch] >= 1);                 /* off at init */
    }
    supervisor_tick(&s, 100);
    for (uint8_t ch = 0; ch < CYCLER_NUM_CHANNELS; ch++) {
        CHECK(fake_applied[ch].mode == POWER_OFF);
    }
}

static void test_SAF_007_supervisor_sensor_loss_forces_off(void)
{
    supervisor_t s; safety_limits_t l; profile_t p;
    safety_limits_default(&l); test_profile(&p); fake_reset();
    CHECK(supervisor_init(&s, &p, &l) == PROFILE_OK);
    CHECK(supervisor_start(&s, 0, 0));
    supervisor_tick(&s, 100);
    CHECK(supervisor_any_running(&s));

    fake_ok[0] = false;                                 /* sensor path dies */
    supervisor_tick(&s, 200);
    CHECK(s.channel[0].state == CS_FAULT);
    CHECK(supervisor_any_fault(&s));
    CHECK(fake_applied[0].mode == POWER_OFF);
    CHECK(s.channel[1].state == CS_IDLE);               /* other channels unaffected */
}

static void test_SAF_008_supervisor_refuses_invalid_profile(void)
{
    supervisor_t s; safety_limits_t l; profile_t p;
    safety_limits_default(&l); test_profile(&p); fake_reset();
    p.charge_v_mv = 4400;
    CHECK(supervisor_init(&s, &p, &l) == PROFILE_ERR_CHARGE_V);
    CHECK(!supervisor_start(&s, 0, 0));
    CHECK(!supervisor_start(&s, 99, 0));
}

int main(void)
{
    RUN(test_MEAS_003_coulomb_constant_current);
    RUN(test_MEAS_004_coulomb_gap_not_integrated);
    RUN(test_MEAS_004_coulomb_millis_wraparound);
    RUN(test_SAF_006_firmware_limits_are_tighter_than_hardware);
    RUN(test_SAF_safety_check_faults);
    RUN(test_SAF_008_profile_validation);
    RUN(test_SAF_008_invalid_profile_never_starts);
    RUN(test_SAF_011_deeply_discharged_cell_is_rejected_not_charged);
    RUN(test_SAF_011_low_cell_is_precharged_before_cc);
    RUN(test_SYS_005_self_discharging_cell_is_rejected);
    RUN(test_SYS_005_high_resistance_cell_is_rejected);
    RUN(test_SAF_007_missing_measurement_faults_and_turns_off);
    RUN(test_SAF_010_faults_latch_until_cleared);
    RUN(test_SAF_009_charge_outside_temperature_window_faults);
    RUN(test_SYS_004_full_cycle_logs_capacity_and_voltages);
    RUN(test_SYS_002_full_cycle_never_exceeds_charge_voltage);
    RUN(test_SAF_005_supervisor_forces_idle_channels_off);
    RUN(test_SAF_007_supervisor_sensor_loss_forces_off);
    RUN(test_SAF_008_supervisor_refuses_invalid_profile);

    printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return (g_failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
