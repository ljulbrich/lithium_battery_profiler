# CLAUDE.md: STM32 firmware

<!--
TEMPLATE NOTE: this file is also a reusable template for STM32 projects. Copy `CLAUDE.md` and `.claude/`
into a new firmware repository and change every section marked [PROJECT]. Everything else is general
practice for bare-metal STM32 work with Claude Code. Keep this file short enough to be read in full.
-->

## What this is [PROJECT]

Firmware for a 4-channel lithium-cell cycler (charge, discharge, log capacity and voltages) on an
STM32H743. Hardware is designed in KiCad under `../hardware/kicad/`. Requirements live in
`../docs/requirements.md` with IDs (SYS-, SAF-, MEAS-, ...). **This firmware can drive power stages that
charge and discharge real lithium cells. Safety rules below are not negotiable.**

## Commands

Run from `firmware/`. Presets are in `CMakePresets.json`. Works the same in PowerShell, cmd and bash.

| Task | Command |
| --- | --- |
| Host unit tests (native compiler) | `cmake --preset host && cmake --build --preset host && ctest --preset host` |
| Firmware build (Debug) | `cmake --preset debug && cmake --build --preset debug` |
| Firmware build (Release) | `cmake --preset release && cmake --build --preset release` |
| Flash (needs the user's OK, see below) | `openocd -f openocd.cfg -c "program build/debug/cycler.elf verify reset exit"` |
| Format | `clang-format -i app/src/*.c app/inc/*.h bsp/src/*.c bsp/inc/board.h tests/*.c` |

Needs on PATH: CMake 3.21+, Ninja, a native C compiler (host tests), the Arm GNU Toolchain
`arm-none-eabi-gcc` (firmware), OpenOCD (flashing). The first firmware configure downloads ST's CMSIS
and HAL from GitHub (pinned tags in `cmake/stm32h7.cmake`). Offline: clone those repos and pass
`-DFETCHCONTENT_SOURCE_DIR_CMSIS_CORE=<dir>` (and `..._CMSIS_DEVICE_H7`, `..._STM32H7XX_HAL_DRIVER`).

Build outputs go to `build/` (ignored by git). `build/debug/cycler.elf|.bin|.hex|.map`.

## Layout and layering rules [PROJECT]

```
app/    portable C. NO HAL, NO register access, NO globals. State machine, safety, profile, coulomb counter.
        app/inc/ports.h is the only way app code reaches hardware.
bsp/    everything HAL-specific: clocks, GPIO, UART, watchdog, ports implementation, ISRs, main().
tests/  host unit tests + a fake cell simulator for the app layer.
cmake/  toolchain file and the STM32 target definition.
linker/ linker script for the exact MCU.
```

- `app/` must compile and test on the host. Never include `stm32h7xx_hal.h` (or any HAL/CMSIS header) from
  `app/`. If app code needs hardware, add a function to `ports.h` and implement it in `bsp/` and in a fake in
  `tests/`.
- `bsp/` stays thin: no decisions about cells, limits or profiles.
- New logic goes in `app/` with tests first. New peripherals go in `bsp/` behind `ports.h`.

## Safety rules (do not break these)

1. **OFF is the safe state.** Every unknown, error, stale or missing condition ends with the power stage OFF.
   Default values, reset values and error paths must all be OFF.
2. **Do not loosen a safety limit to make something pass.** Limits live in `app/src/safety.c`. They are tied to
   requirements (SAF-*) and to hardware trip points. To change one: change the requirement in
   `../docs/requirements.md` first, say so, then change the limit and its tests.
3. **Never start a test with an unvalidated profile.** `profile_validate()` gates `cycler_start()`.
4. **No blocking waits in the control path.** No busy loops on hardware flags without a timeout. The
   watchdog must only be serviced from the main loop, never from an ISR or a timer.
5. **Port functions fail safe.** `port_read()` returns false when anything is unavailable or stale;
   `port_force_off()` must not depend on SPI/DAC state.
6. **No new `delay`s around enabling a stage.** Set the DAC first, then enable. Disable, then change the DAC.
7. **Do not weaken or delete a safety test.** If a safety test fails, fix the code or raise it with the user.

## Do not do without asking the user first

- **Flash or run anything on hardware.** A board may have cells attached. Ask, and ask whether cells are
  connected. Never suggest connecting a cell to untested hardware.
- Change a hardware pin assignment (it must match the KiCad schematic) or the linker script.
- Edit `bsp/inc/stm32h7xx_hal_conf.h` modules (changes which ST sources are compiled).
- Commit, push, or change `CMakePresets.json` toolchain settings.
- Add a dependency, a third-party library or an RTOS.

## Coding standards

- C11, `<stdint.h>` fixed-width types, `bool` from `<stdbool.h>`.
- **Integers only in the control path:** mV, mA, ms, deci-°C, µC, nJ. No `float`/`double` in `app/` (tests may
  use `double` for the cell simulator).
- **No dynamic allocation** (`malloc`/`free`), no recursion, no VLAs, no `printf` in ISRs.
- Compile warnings are errors for you to fix: `-Wall -Wextra -Wshadow` are on for our code. Zero warnings.
- Prefer small pure functions. A function that decides takes inputs and returns outputs; the caller does I/O.
- Time: `uint32_t` milliseconds, compared as `now - then` (wrap-safe). Never compare absolute times.
- Shared state between ISR and main: `volatile` plus an atomic or a critical section; keep it to a minimum.
- Units belong in names or comments (`v_mv`, `i_ma`, `rest_ms`). Current: positive = into the cell.
- ISRs: short, no logging, no blocking, no float.

## STM32 specifics [PROJECT]

- MCU: STM32H743ZI (Cortex-M7, 2 MB flash). Dev board: NUCLEO-H743ZI2. Clock: HSI → PLL → 400 MHz (see
  `bsp/src/board.c`; the H743 has no SMPS, LDO supply).
- Memory: stack in DTCM, `.data`/`.bss` in AXI SRAM (RAM_D1). **DMA cannot reach DTCM/ITCM.** If you add DMA,
  put its buffers in AXI SRAM or SRAM1–3 and handle D-cache (invalidate/clean, or an MPU non-cacheable region).
  Only the I-cache is enabled today.
- Generated/vendor code: ST CMSIS/HAL is fetched by CMake and never edited. `stm32h7xx_hal_conf.h` is ours.
- Pin map: `bsp/inc/board.h` (dev board). The cycler PCB map comes from the KiCad MCU sheet. Keep both
  documented in one place.
- Watchdog: IWDG1 about 1 s, frozen while halted in the debugger (Debug builds).
- Peripheral clocks: enable the clock before touching a peripheral; check HAL return values.

## Testing policy

- Every change in `app/` comes with a host test. Test names start with the requirement ID
  (`test_SAF_007_...`). Update the verification matrix in `../docs/requirements.md` §6 when you add one.
- Run the host tests before you say a task is done. Run the firmware build too if you touched `bsp/` or CMake.
- The fake cell in `tests/test_main.c` is for logic tests. It is not a model of a real cell; do not tune limits
  against it.
- Hardware and fault-injection tests are done by the user on the bench; list what needs it.

## Definition of done

- Host tests pass, firmware builds with zero warnings in our code.
- Safety rules above still hold; `/safety-review` finds nothing.
- Requirements and the verification matrix updated if behaviour changed.
- You state what was **not** verified (anything that needs hardware).

## Slash commands and agents (`.claude/`)

`/build`, `/test`, `/flash`, `/safety-review`, `/new-driver`, `/trace`, and the `firmware-safety-reviewer`
agent. Permissions are in `.claude/settings.json`: builds and tests are allowed; flashing, committing and
pushing ask first; destructive commands are denied.
