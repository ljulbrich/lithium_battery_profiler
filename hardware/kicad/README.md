# KiCad project: Lithium Cell Cycler

A skeleton: the sheet structure, the interfaces between sheets, the design rules and the floorplan are in
place. **No parts are placed yet.** Requirements: [../../docs/requirements.md](../../docs/requirements.md).

The files use the KiCad 7 file format. They were checked by loading them with KiCad 7.0.11 (all 8 sheets
load, the board loads and exports). Newer KiCad versions open this format and upgrade it when you save.
ERC and DRC have **not** been run on them: the KiCad 7 command line has no ERC/DRC, so run both from the
GUI the first time you open the project.

## Files

| File | Purpose |
| --- | --- |
| `cycler.kicad_pro` | Project settings: net classes, net-class patterns, board design rules |
| `cycler.kicad_sch` | Root sheet: Connectors, Channel1–4, MCU, Power, joined by net labels |
| `connectors.kicad_sch` | Cell fixtures (4 × Kelvin + NTC), DC input, USB |
| `channel.kicad_sch` | One channel. **One file, four instances** (Channel1–4) |
| `mcu.kicad_sch` | STM32H743, SPI, enables, fault inputs, USB, fan |
| `power.kicad_sch` | Input protection, shared 5.5 V buck, low-noise rails, fan |
| `cycler.kicad_pcb` | 4-layer board with a placeholder outline and floorplan zones |
| `cycler.kicad_dru` | Custom DRC rules |
| `libs/` | Project-specific symbol and footprint libraries (empty) |

## How the sheets connect

Each sub-sheet has **hierarchical labels** (its interface). The root sheet has a **sheet pin** for each one,
with a **net label** at the pin end; labels with the same name join. This avoids drawing wires on the root
sheet.

- Shared nets keep one name: `SPI_SCK`, `SPI_MOSI`, `SPI_MISO`, `V5P5`, `V5A`, `V3P3A`, `V3P3`, `VIN_12V`.
- Per-channel nets are named `CHn_<signal>`: `CH1_CS_DAC`, `CH2_FAULT_N`, `CH3_CELL_POS_S`, ...
- Inside `channel.kicad_sch` the names are generic (`CS_DAC`, `CELL_POS_S`), so the same file serves all four
  channels. Edit the channel once and all four change.
- Ground is global. Use `power:GND` symbols; do not route ground through sheet pins.
- Do not rename a hierarchical label without renaming the matching sheet pin and root label.

ERC will report dangling hierarchical labels until parts are placed. That is expected for a skeleton.

## Net classes

| Class | Nets | Track | Clearance |
| --- | --- | --- | --- |
| `Default` | everything else | 0.25 mm | 0.15 mm |
| `Power_HC` | `*V5P5*`, `*VIN_12V*` | 1.0 mm | 0.2 mm |
| `Force_HC` | `*CELL_POS_F*`, `*CELL_NEG_F*` | 1.5 mm | 0.2 mm |
| `Kelvin_Sense` | `*CELL_POS_S*`, `*CELL_NEG_S*` | 0.2 mm | 0.2 mm |

`cycler.kicad_dru` adds: high-current tracks ≥ 1.0 mm, 0.4 mm clearance between Kelvin sense and power/force
nets, 0.5 mm copper-to-edge, 0.5 mm hole-to-hole. Trace widths for 1.5 A on outer copper (1 oz) are a
starting point: **check them against IPC-2152 for your temperature rise** and widen the force and
V5P5 tracks if needed.

## Layout rules (apply when you start the board)

1. **Floorplan** (drawn on `Dwgs.User`): power section at the left, analog measurement in the middle,
   MCU and USB at the right, cell connectors along one edge. Heat sources stay away from the ADC, the
   reference, the shunts and the NTCs.
2. **Kelvin sensing:** the force path carries the current; the sense traces go straight from the cell contact
   to the ADC inputs and never share a trace with the force path. The shunt has its own 4-terminal pads.
3. **Stackup** (set in the board): 4 layers, 1.6 mm. Outer copper 1 oz carries the current. Use a solid ground
   plane on In1 and power on In2; do not cut the ground plane under the ADC and reference.
4. **Heat:** the discharge MOSFETs (about 6.3 W per channel) sit on copper pours with thermal vias and a
   heatsink; leave room for airflow and the fan.
5. **Fail-safe:** put the EN pull-down resistors near the enable connectors, not near the MCU.
6. **Test points** on SPI, `CHn_EN`, `CHn_FAULT_N` and every rail (HW-003).
7. **Fabrication limits:** the rules in `cycler.kicad_pro` are conservative. Compare them with your fab's
   capabilities before ordering.

## Build-out order

1. **Simulate first.** Model the CC/CV charge loop and CC discharge load in ngspice (MOSFET gate capacitance,
   shunt, a cell model with series resistance). Fix loop stability before drawing the channel.
2. **Channel sheet:** charge stage, discharge stage, shunt, ADC, DAC, reference, protection latch. This is
   the risky part; do it before the rest.
3. **Power sheet**, then **MCU sheet** (use the dev-board pin map in `firmware/bsp/inc/board.h` and update it
   when the pins are assigned), then **connectors**.
4. Assign footprints, annotate, run ERC until clean.
5. Layout, run DRC until clean.
6. Review (below), then order.

## Pre-order review checklist

- [ ] Every footprint checked against its datasheet land pattern. Print the board at 1:1 and test-fit the
      awkward parts on paper.
- [ ] Every IC pin checked against the datasheet, including power pins, enable pins and unused inputs.
- [ ] Power sequencing: all stages stay OFF until PWR_GOOD and the MCU have started.
- [ ] Reset, brown-out and an unpowered MCU leave `CHn_EN` low (SAF-005).
- [ ] OV/UV/OC/OT trip thresholds calculated and checked against the component tolerances (SAF-001..004).
- [ ] The under-voltage trip disables the discharge stage only (SAF-002).
- [ ] Force and sense routing reviewed for every channel.
- [ ] Heatsink, fan and enclosure fit; fuse, reverse-polarity and TVS parts present.
- [ ] ERC and DRC clean, or each remaining item explained (HW-002).
- [ ] A second person has looked at the channel sheet and the protection circuit.

## Starter part candidates (verify datasheets, availability and ratings before using)

| Function | Candidate class |
| --- | --- |
| Current / voltage ADC | 24-bit delta-sigma ADC with differential inputs (ADS131M04 class) |
| DAC | 16-bit SPI DAC (DAC80508 / DAC8568 class) |
| Reference | Low-drift 2.5 V reference (ADR4525 / REF5025 class) |
| Op-amps | Zero-drift, rail-to-rail (OPA2188 / OPA2192 class) |
| Shunt | 4-terminal, ≤ 50 ppm/°C, low-inductance |
| Isolated USB | ADuM3160 class |
| Cell holder | Kelvin-style 4-wire contacts |
