# Firmware

STM32H743 firmware for the 4-channel lithium-cell cycler. The cell logic (state machine, safety limits,
profiles, coulomb counter) is portable C that is unit-tested on your PC. The hardware layer (`bsp/`) is a
working skeleton for the NUCLEO-H743ZI2: clocks, GPIO, UART log, watchdog. **`bsp/src/port_stm32.c` is a stub**:
it reports "measurement unavailable", so the firmware safely faults instead of driving anything. The ADC,
DAC and enable-pin drivers are written once the KiCad schematic is final.

## Tools to install (Windows)

| Tool | For | Notes |
| --- | --- | --- |
| CMake 3.21+ | build system | `winget install Kitware.CMake` |
| Ninja | build backend | `winget install Ninja-build.Ninja` |
| Arm GNU Toolchain (`arm-none-eabi-gcc`) | firmware build | from developer.arm.com, tick "Add to PATH" |
| A native C compiler | host unit tests | MSYS2 UCRT64 `gcc`, or LLVM clang, or Visual Studio Build Tools |
| OpenOCD | flashing and debugging | xPack OpenOCD or MSYS2 package |
| Git | the CMake download of ST libraries | `winget install Git.Git` |

Check with: `cmake --version`, `ninja --version`, `arm-none-eabi-gcc --version`, `gcc --version`.

## Run the unit tests (no hardware needed)

```
cd firmware
cmake --preset host
cmake --build --preset host
ctest --preset host
```

Expected: all tests pass (19 tests, 203 checks as delivered). If your native compiler is not found by default,
pass `-DCMAKE_C_COMPILER=gcc`.

## Build the firmware

```
cmake --preset debug
cmake --build --preset debug
```

The first configure downloads ST's CMSIS and HAL (pinned versions, see `cmake/stm32h7.cmake`). Outputs:
`build/debug/cycler.elf`, `.bin`, `.hex`, `.map`, and a size summary.

Offline or behind a proxy: clone the three ST repositories yourself and point CMake at them:

```
cmake --preset debug ^
  -DFETCHCONTENT_SOURCE_DIR_CMSIS_CORE=C:/libs/CMSIS_5 ^
  -DFETCHCONTENT_SOURCE_DIR_CMSIS_DEVICE_H7=C:/libs/cmsis_device_h7 ^
  -DFETCHCONTENT_SOURCE_DIR_STM32H7XX_HAL_DRIVER=C:/libs/stm32h7xx_hal_driver
```

(PowerShell: use a backtick instead of `^`.) The tags to check out are in `cmake/stm32h7.cmake`.

## Flash (Nucleo board, ST-LINK)

```
openocd -f openocd.cfg -c "program build/debug/cycler.elf verify reset exit"
```

**Do this with no cells connected.** With the stub port layer, pressing the blue button B1 should light the red LED (LD3) and print a
fault over the ST-LINK virtual COM port (USART3, 115200 8N1).

## What you should see on the Nucleo

- LD1 (green) lights while a test is running; LD3 (red) lights when a channel is faulted.
- Pressing B1 requests a test start on channel 0. Because the stub cannot read a measurement, the channel
  faults and stays OFF (red LED). That is the intended fail-safe behaviour for now.

## Layout

```
app/      portable logic: safety, profile, coulomb, state machine, supervisor, ports.h interface
bsp/      HAL-specific code: clocks, GPIO, UART, watchdog, port_stm32.c (stub), main
tests/    host unit tests and the fake-cell simulator
cmake/    toolchain file and STM32 target
linker/   linker script (STM32H743ZI, 2 MB flash)
claude-template/  Claude Code settings, slash commands and safety-review agent (rename to .claude, see its README)
CLAUDE.md project rules for Claude Code
```

## Next steps (in order)

1. Finish the KiCad schematic; fix the real pin map; update `bsp/inc/board.h`.
2. Implement `port_read()` (ADC over SPI, scaling, staleness and range checks) and `port_apply()` (DAC set,
   then enable) in `bsp/src/port_stm32.c`. Use `/new-driver` in Claude Code.
3. Add the persistent log (SD card or USB) and the host-side CSV export.
4. Bench-test each protection with a dummy load and a bench supply, before any cell goes in.
