# CLAUDE.md (project root)

Lithium-cell profiler: KiCad hardware + STM32H743 firmware. Start with `README.md`.

- Firmware work: read and follow `firmware/CLAUDE.md` (commands, layering, safety rules).
- Hardware work: read `hardware/kicad/README.md` (conventions, net classes, build-out order).
- Requirements and decisions: `docs/requirements.md`, `docs/design-decisions.md`. If a change affects a
  requirement (SAF-*, MEAS-*, ...), update the requirement first and say so.
- This device charges and discharges real lithium cells. OFF is the safe state. Never loosen a safety limit
  to make something pass, and never flash or run anything on hardware without asking the user.
- Do not describe the cells as any specific cell format in the docs. They are "single cell, assumed 300 to
  1500 mAh, LCO/NMC, 4.2 V max".
- KiCad files are text; edit with care, and prefer asking the user to make schematic edits in the GUI.
  Do not hand-edit `.kicad_pcb` or `.kicad_sch` unless the user asks.
