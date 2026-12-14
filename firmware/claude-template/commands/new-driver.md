---
description: Add a hardware driver behind the ports interface, with host tests first
argument-hint: <what the driver does, e.g. "SPI ADC read for channel measurements">
---

Add a driver for: $ARGUMENTS

Follow this order. Stop and ask the user if a step needs a pin assignment, a part number or a limit that is
not in the KiCad schematic, `bsp/inc/board.h` or `../docs/requirements.md`.

1. **Requirement.** Find or add the requirement ID this serves in `../docs/requirements.md`.
2. **Portable logic first** (`app/`): put everything that is not register access there (scaling, filtering,
   range and staleness checks, state), with host tests named `test_<REQ-ID>_...`.
3. **Interface.** If the app layer needs something new from hardware, extend `app/inc/ports.h` and add a fake
   in `tests/test_main.c`.
4. **Hardware layer** (`bsp/src/`): the thin HAL code. Check every HAL return value. Enable clocks first.
   No decisions here. On any error, make `port_read()` return false / leave the stage OFF.
5. **Fail-safe check:** what happens if this driver stalls, returns garbage or is never initialised? It must
   end OFF. Add a test for the portable part of that.
6. **Verify:** `/test`, then `/build`, then `/safety-review`.
7. **Report** what is verified by tests and what needs bench testing.
