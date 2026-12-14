# Lithium Cell Cycler: Vape Cell Design Decisions

2026-10-20 · exported from the Claude Doc "Lithium Cell Cycler: Vape Cell Design Decisions"

This file records the design decisions behind the project. The numbered requirements that come out of
them are in [requirements.md](requirements.md).

## What vape cells change

Salvaged vape cells are used, unprotected and of unknown capacity, so the cycler needs stricter safety, lower current and rates set in mA instead of C.

- **No protection circuit.** The cycler board is the only protection, so hardware limits must work without the MCU.
- **Unknown capacity.** Run the first pass at a fixed low current (about 100–200 mA), then calculate the C-rate afterward and log both.
- **Deeply discharged cells.** Many will have self-discharged to near zero volts. Reject cells below about 2.0 V instead of charging them. Cells between 2.0 and about 2.8 V get a precharge at only 0.05–0.1C.
- **Damaged cells.** Reject any cell that is swollen, dented, punctured or hot. Use insulated tools when extracting cells, and tape the tabs immediately.
- **Inspect stage before cycling.** Measure open-circuit voltage, rest and re-measure to check self-discharge (an internal short shows up as voltage drift), and measure DCIR with a pulse. Failed cells go to a reject bin.
- **Handling.** Wear gloves, since e-liquid residue is common.

## Proposed spec

The design targets four independent channels at up to 1.5 A each, with 4.2 V as the maximum cell voltage. These are assumptions to confirm against the cells you actually have.

| Item | Proposed value |
| --- | --- |
| Cells | Single cell, assumed 300–1500 mAh, LCO/NMC, 4.2 V max |
| Channels | 4 independent |
| Max continuous current | 1.5 A per channel (covers 1C for typical vape cells, with margin) |
| Pulse current | Up to 2 A for short DCIR pulses |
| Charge cutoff | 4.20 V max, CV taper to C/10 or C/20 |
| Discharge cutoff | 3.0 V default (conservative), 2.75 V selectable |
| Hardware trip limits | Over-voltage about 4.30 V, under-voltage about 2.0 V, plus per-channel over-current and over-temperature |
| Rate units | mA, with the C-rate calculated after the capacity is measured |

## Linear discharge versus regenerative

Linear discharge is the right choice for now: at 1.5 A and 4 channels it turns about 6.3 W per channel (about 25 W total) into heat, which a heatsink and fan can handle.

The alternative is a regenerative stage, a bidirectional buck-boost that feeds the cell's energy back into the supply. Reasons you might want it later:

- **Heat in a sealed enclosure.** This is the main limit, since four channels discharging at once make about 25 W.
- **Higher currents.** Above about 3–5 A, linear loads become impractical.
- **Energy cost** of long-duration testing across many cells.
- **Compactness**, because no large heatsinks are needed.

The regenerative design adds stability concerns in both directions, switching noise next to precision measurement, and a harder bring-up. Revisit it only if current or channel count grows.

For now, size the heatsink for 6.3 W per channel, add a fan, and have the firmware derate current when the heatsink NTC gets too hot.

## Input supply: 12 V / 4 A

A 12 V / 4 A brick is enough: charging four cells at 1.5 A from about 5.5 V is roughly 33 W, or about 3 A at 12 V. A 5 V input would need about 8 A.

```mermaid
flowchart LR
    brick["12 V brick<br/>4 A input"] --> prot["Input protection<br/>polarity, TVS, fuse"]
    prot --> buck["Shared buck<br/>to about 5.5 V"]
    prot --> rails["Low-noise rails<br/>5 V and 3.3 V"]
    prot --> fan["Fan<br/>12 V direct"]
    buck -- "5.5 V" --> charge["Charge stages<br/>linear, 4 channels"]
    rails --> logic["Logic and analog<br/>MCU, ADC, DAC, ref"]
    style buck fill:#e6f0fb,stroke:#1a73e8,stroke-width:2px
```

The shared pre-regulator keeps linear charge heat to about 2–4 W per channel instead of about 12 W from a raw 12 V rail.

## Enclosure

The enclosure has to shed up to about 25 W while keeping a failing cell away from the electronics.

- Separate the heat-producing power section (MOSFETs and heatsinks) from the precision analog section.
- Use forced airflow, with the fan controlled by the heatsink NTC. Add fan-failure detection or a temperature cutback so the board derates safely.
- Mount cell fixtures outside the enclosure, or in a vented, isolated compartment, with a metal or ceramic cup per channel and a cable back to the board.
- Add a physical power switch.
- On power loss, over-voltage or brownout, every stage defaults to off.

## Per-cell test flow

Each cell is inspected before it is charged, and any cell that fails goes to the reject bin.

```mermaid
flowchart LR
    inspect["Inspect<br/>OCV, rest, DCIR"] --> charge["Charge<br/>CC, then CV taper"]
    charge --> rest1["Rest<br/>30 min"]
    rest1 --> discharge["Discharge<br/>CC to cutoff"]
    discharge --> rest2["Rest<br/>optional repeat"]
    rest2 --> storage["Storage charge<br/>to about 3.8 V"]
    storage --> grade["Grade<br/>A, B or reject"]
    inspect -- fails --> reject["Reject bin<br/>quarantine"]
    grade --> reject
    style reject fill:#fbe9e9,stroke:#d93025,stroke-width:2px
```

Grades come from capacity, DCIR and self-discharge, and the log feeds your profile generator.

## Decisions made since the first draft

- The cells are described by the owner as knock-off cells of a common cylindrical size. Their labelled
  capacity is not trusted: the first pass runs at low current and the C-rate is calculated after measurement.
  The 1.5 A per channel limit was confirmed by the owner.
- "NMC" and "LCO" are lithium-ion cathode chemistries (lithium nickel manganese cobalt oxide and lithium
  cobalt oxide), not nickel-cadmium. The 4.20 V charge limit applies. If a cell turns out to be LiFePO4
  (3.65 V max) the limits must change, so check cell markings when you can.
