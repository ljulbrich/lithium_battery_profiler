# Requirements: Lithium Cell Cycler

Status: **Draft 0.1** (2026-10-20). Every number is a proposal taken from
[design-decisions.md](design-decisions.md) and must be confirmed against the real cells and parts.

Scope: a 4-channel charge/discharge tester for single-cell lithium-ion cells salvaged from disposable
vapes. It logs, per cell: nominal voltage, charge cutoff voltage, discharge cutoff voltage, capacity and the
charge/discharge rates, and grades the cell.

Out of scope for v1: other chemistries (LiFePO4, NiMH, ...), series/parallel packs, regenerative discharge,
currents above 2 A, balancing.

Each requirement has an ID. Firmware tests start with the ID they verify (for example
`test_SAF_007_...`), so `grep -rn "SAF-007\|SAF_007"` finds the requirement, the code and the test.

**Verification methods:** T = automated test (host unit test), S = simulation, I = inspection / review,
M = measurement on the bench, F = fault-injection on hardware.

## 1. System

| ID | Requirement | Verify |
| --- | --- | --- |
| SYS-001 | The system shall test up to 4 cells at the same time, each on an independent channel. Each channel connects to its cell with 4-wire Kelvin sensing plus a cell NTC. | I, M |
| SYS-002 | The system shall support single-cell Li-ion (LCO/NMC) only. The charge voltage shall never be commanded above 4.20 V. | T |
| SYS-003 | A test profile shall define the charge voltage, charge current, taper current, discharge cutoff voltage and discharge current. Rates shall be stored in mA, not C. | T |
| SYS-004 | For every cell the system shall log: open-circuit voltage at insertion, DCIR, charge cutoff voltage, discharge cutoff voltage, charge and discharge currents, discharge capacity (mAh), energy (mWh), nominal voltage (energy / capacity), end voltage and grade. | T |
| SYS-005 | Before any charging the system shall inspect the cell (open-circuit voltage, self-discharge over a rest, DCIR) and reject cells that fail. A rejected cell shall never be charged. | T |
| SYS-006 | The system shall send results and live data to a PC over USB, and accept profiles from it. (Not started; see open questions.) | M |

## 2. Safety

The hardware protection is authoritative. The firmware checks are an earlier, second layer and use tighter limits.

| ID | Requirement | Verify |
| --- | --- | --- |
| SAF-001 | Each channel shall have a hardware over-voltage trip at about 4.30 V that latches and forces both power stages off, independent of the MCU. | F |
| SAF-002 | Each channel shall have a hardware under-voltage trip at about 2.0 V that disables the discharge stage only (it shall not block charging of low cells). | F |
| SAF-003 | Each channel shall have a hardware over-current trip that latches and forces both stages off. | F |
| SAF-004 | Each channel shall have a hardware over-temperature trip on the cell NTC, and the heatsink shall be monitored. | F |
| SAF-005 | Every power stage shall default to OFF on MCU reset, MCU brown-out, an unpowered MCU, watchdog reset and loss of PWR_GOOD. Enable lines shall have pull-downs. | F, T |
| SAF-006 | Firmware limits shall be tighter than the hardware trips: over-voltage 4.25 V (hardware 4.30 V), discharge under-voltage 2.5 V (hardware 2.0 V). | T |
| SAF-007 | If a channel's measurement is unavailable while a test is running, the firmware shall fault that channel and turn its stages off. | T |
| SAF-008 | The firmware shall validate every profile against the safety limits and shall not start a test with an invalid profile. | T |
| SAF-009 | The firmware shall charge only while the cell temperature is inside the profile's charge window (default 10–45 °C). | T |
| SAF-010 | A fault shall latch until it is cleared explicitly. A fault that goes away shall not restart the test. | T |
| SAF-011 | Cells below 2.0 V shall be rejected, not charged. Cells between 2.0 V and 2.8 V shall be precharged at 0.05–0.1C (profile default: 50 mA) before the main charge. | T |
| SAF-012 | Cells shall sit in an external fixture or vented compartment, outside the electronics enclosure, one metal or ceramic cup per channel. Each channel shall have a fuse and reverse-polarity protection. Channels shall not share a cell negative at the fixture. | I |

## 3. Measurement

| ID | Requirement | Verify |
| --- | --- | --- |
| MEAS-001 | Cell voltage accuracy shall be within ±0.1 % (about ±4 mV at 4.2 V) after calibration, sensed at the cell contacts. | M |
| MEAS-002 | Current accuracy shall be within ±0.2 % of reading ±1 mA after calibration. | M |
| MEAS-003 | Capacity shall be computed by coulomb counting the discharge phase only, with accuracy within ±0.5 %. | T, M |
| MEAS-004 | Measurements shall be taken at least every 100 ms. Integration gaps longer than 2 s shall be flagged and not integrated. | T |

## 4. Power and thermal

| ID | Requirement | Verify |
| --- | --- | --- |
| PWR-001 | The system shall run from a 12 V / 4 A DC input with reverse-polarity protection, a TVS, a fuse or PTC and a power switch. | I |
| PWR-002 | A shared buck regulator shall produce about 5.5 V (V5P5) for the four charge stages, sized for 4 × 1.5 A (about 33 W) with margin. | M |
| PWR-003 | Low-noise analog and digital rails (V5A, V3P3, V3P3A) shall be separate from the switching buck output. | I |
| THM-001 | Each channel shall dissipate about 6.3 W continuously (1.5 A at 4.2 V, linear discharge) without exceeding the heatsink limit, with forced airflow. | M |
| THM-002 | The firmware shall reduce current when the heatsink NTC is too hot, and shall fault above 85 °C. The fan shall have tach feedback. | T, M |

## 5. Firmware and hardware process

| ID | Requirement | Verify |
| --- | --- | --- |
| FW-001 | The control, safety and measurement logic shall be portable C with no HAL dependency, and shall be covered by host unit tests that run without hardware. | T |
| FW-002 | The control path shall use integer arithmetic and no dynamic allocation. | I |
| FW-003 | The firmware shall run an independent watchdog (about 1 s) that is serviced only from the main loop. | I, F |
| HW-001 | The hardware shall be a KiCad project in `hardware/kicad/`, with the sheet structure and net names documented in its README. | I |
| HW-002 | ERC and DRC shall be clean (or each remaining item explained) before any board order. | I |
| HW-003 | The board shall have test points for SPI, EN and FAULT_N per channel, and for each supply rail. | I |

## 6. Verification matrix (firmware tests that exist today)

| Requirement | Host test |
| --- | --- |
| SYS-002 | `test_SYS_002_full_cycle_never_exceeds_charge_voltage` |
| SYS-004 | `test_SYS_004_full_cycle_logs_capacity_and_voltages` |
| SYS-005 | `test_SYS_005_self_discharging_cell_is_rejected`, `test_SYS_005_high_resistance_cell_is_rejected` |
| SAF-005 | `test_SAF_005_supervisor_forces_idle_channels_off` |
| SAF-006 | `test_SAF_006_firmware_limits_are_tighter_than_hardware` |
| SAF-007 | `test_SAF_007_missing_measurement_faults_and_turns_off`, `test_SAF_007_supervisor_sensor_loss_forces_off` |
| SAF-008 | `test_SAF_008_profile_validation`, `test_SAF_008_invalid_profile_never_starts`, `test_SAF_008_supervisor_refuses_invalid_profile` |
| SAF-009 | `test_SAF_009_charge_outside_temperature_window_faults` |
| SAF-010 | `test_SAF_010_faults_latch_until_cleared` |
| SAF-011 | `test_SAF_011_deeply_discharged_cell_is_rejected_not_charged`, `test_SAF_011_low_cell_is_precharged_before_cc` |
| MEAS-003 | `test_MEAS_003_coulomb_constant_current` |
| MEAS-004 | `test_MEAS_004_coulomb_gap_not_integrated`, `test_MEAS_004_coulomb_millis_wraparound` |

Everything else needs hardware (F, M) or review (I) and has no automated test yet.

## 7. Open questions

1. **Cell identity.** The cells are described as knock-offs. Their labelled capacity cannot be trusted, and
   some may be missing safety features. Check markings for any LiFePO4 cell (3.65 V max).
2. **Grade thresholds.** The defaults (A ≥ 1000 mAh and DCIR ≤ 150 mΩ, B ≥ 500 mAh, reject DCIR > 400 mΩ)
   are placeholders. Set them from the first batch of measured cells.
3. **Self-discharge limit.** 15 mV over 10 minutes is a guess. Measure good and bad cells first.
4. **USB / PC interface (SYS-006).** Decide the protocol (line-based text or binary) and the profile format.
5. **HSE crystal and pin map.** The firmware uses the dev board pin map until the MCU sheet is done.
6. **Regenerative discharge.** Revisit only if current or channel count grows.
