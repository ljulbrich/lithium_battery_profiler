# Lithium Battery Profile Generator

A 4-channel charge/discharge tester that profiles lithium cells salvaged from disposable vapes: nominal
voltage, charge cutoff, discharge cutoff, capacity and the rates used, logged per cell. Designed for
unprotected, unknown-capacity cells (assumed 300 to 1500 mAh, LCO/NMC, 4.2 V max) in an external fixture.

**Status: skeleton.** Nothing here has been built as hardware or tested with a cell. Read the design doc
before building anything, and bench-test every protection with a dummy load before connecting a cell.

## Contents

| Path | What |
| --- | --- |
| `docs/design-decisions.md` | The design: architecture, power, protection, measurement, firmware plan, decisions made |
| `docs/requirements.md` | Requirements with IDs, verification matrix, open questions |
| `hardware/kicad/` | KiCad project skeleton: hierarchical sheets, net classes, DRC rules, board outline and floorplan |
| `firmware/` | STM32H743 firmware skeleton, host unit tests, CMake presets |
| `firmware/CLAUDE.md`, `firmware/claude-template/` (rename to `.claude`) | Claude Code template: rules, permissions, slash commands, safety-review agent |
| `CLAUDE.md` | Project-level guidance for Claude Code |

## Quick start

1. Read `docs/design-decisions.md` and `docs/requirements.md`.
2. Run the firmware tests: see `firmware/README.md`.
3. Open `hardware/kicad/cycler.kicad_pro` in KiCad 8 or newer; read `hardware/kicad/README.md`; run ERC and DRC.
4. Start Claude Code in this folder (`claude`) and use `/build`, `/test`, `/safety-review` from `firmware/`.

## Safety

Lithium cells can vent and burn. The design uses analog constant-current/constant-voltage control with
independent hardware protection (overvoltage, undervoltage, overcurrent, over-temperature) so a firmware bug
cannot overcharge a cell. Do not bypass it, do not leave cells unattended during early testing, and keep
cells on a non-flammable surface with a suitable extinguisher or sand nearby.
