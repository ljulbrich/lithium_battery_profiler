---
description: Flash the firmware to the connected board (asks first)
allowed-tools: Bash(openocd *), Bash(cmake *)
---

Flash `build/debug/cycler.elf` with OpenOCD. **Do not run anything yet.** First ask the user, in one
message, and wait for the answer:

1. Is the board connected over ST-LINK and is the firmware freshly built (offer to run `/build` first)?
2. **Are any cells connected to the board or its fixtures right now?** If yes or unsure, stop: do not flash.
   The port layer is a stub today, but the rule stays so it still holds once real drivers exist.

Only after the user confirms, run:

`openocd -f openocd.cfg -c "program build/debug/cycler.elf verify reset exit"`

Report whether verify passed. If OpenOCD cannot find the probe, report the error and the likely cause
(driver, cable, another debugger session); do not retry in a loop.
