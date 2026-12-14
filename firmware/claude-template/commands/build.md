---
description: Build the STM32 firmware (Debug) and report size and warnings
allowed-tools: Bash(cmake *), Bash(ninja *), Bash(arm-none-eabi-size *)
---

Build the firmware image from `firmware/`:

1. `cmake --preset debug` (the first run downloads ST's CMSIS/HAL; if it fails offline, say so and point to the
   offline option in `CLAUDE.md`).
2. `cmake --build --preset debug`.

Report:
- Success or the first error, with the file and line.
- Any warning in **our** code (`app/`, `bsp/`). Fix those. Ignore vendor (ST) warnings.
- The memory-usage summary (FLASH and RAM regions) and the change since the last build if you know it.

Do not flash. Do not touch the linker script or `CMakePresets.json` to make a build pass; stop and ask.
