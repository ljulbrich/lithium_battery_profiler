# STM32H743 firmware target. Included from the top-level CMakeLists.txt when cross compiling.
#
# [PROJECT] To retarget another H7 part: change ST_DEVICE_DEFINE, the startup
# file name, and the linker script (memory sizes differ per part).
enable_language(ASM)

set(ST_DEVICE_DEFINE   STM32H743xx)
set(ST_STARTUP_FILE    startup_stm32h743xx.s)
set(ST_LINKER_SCRIPT   ${CMAKE_SOURCE_DIR}/linker/STM32H743ZITx_FLASH.ld)

# ---- ST drivers, fetched at configure time (pinned tags) -------------------
# Offline? Clone the three repos yourself and pass
#   -DFETCHCONTENT_SOURCE_DIR_CMSIS_CORE=... etc. (see CLAUDE.md).
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
# These repos have no CMakeLists.txt; SOURCE_SUBDIR points at a directory that
# does not exist so FetchContent only downloads them and never add_subdirectory()s them.
FetchContent_Declare(cmsis_core
  GIT_REPOSITORY https://github.com/STMicroelectronics/cmsis_core.git
  GIT_TAG        v5.9.0
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  _no_cmake)
FetchContent_Declare(cmsis_device_h7
  GIT_REPOSITORY https://github.com/STMicroelectronics/cmsis_device_h7.git
  GIT_TAG        v1.10.7
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  _no_cmake)
FetchContent_Declare(stm32h7xx_hal_driver
  GIT_REPOSITORY https://github.com/STMicroelectronics/stm32h7xx_hal_driver.git
  GIT_TAG        v1.11.6
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  _no_cmake)
FetchContent_MakeAvailable(cmsis_core cmsis_device_h7 stm32h7xx_hal_driver)

set(CPU_FLAGS -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard)

# ---- HAL + CMSIS device as a static library --------------------------------
set(HAL_SRC ${stm32h7xx_hal_driver_SOURCE_DIR}/Src)
add_library(st_hal STATIC
  ${HAL_SRC}/stm32h7xx_hal.c
  ${HAL_SRC}/stm32h7xx_hal_cortex.c
  ${HAL_SRC}/stm32h7xx_hal_dma.c
  ${HAL_SRC}/stm32h7xx_hal_dma_ex.c
  ${HAL_SRC}/stm32h7xx_hal_exti.c
  ${HAL_SRC}/stm32h7xx_hal_flash.c
  ${HAL_SRC}/stm32h7xx_hal_flash_ex.c
  ${HAL_SRC}/stm32h7xx_hal_gpio.c
  ${HAL_SRC}/stm32h7xx_hal_iwdg.c
  ${HAL_SRC}/stm32h7xx_hal_pwr.c
  ${HAL_SRC}/stm32h7xx_hal_pwr_ex.c
  ${HAL_SRC}/stm32h7xx_hal_rcc.c
  ${HAL_SRC}/stm32h7xx_hal_rcc_ex.c
  ${HAL_SRC}/stm32h7xx_hal_uart.c
  ${HAL_SRC}/stm32h7xx_hal_uart_ex.c
  ${cmsis_device_h7_SOURCE_DIR}/Source/Templates/system_stm32h7xx.c)
target_include_directories(st_hal PUBLIC
  ${CMAKE_SOURCE_DIR}/bsp/inc                                  # stm32h7xx_hal_conf.h
  ${stm32h7xx_hal_driver_SOURCE_DIR}/Inc
  ${cmsis_device_h7_SOURCE_DIR}/Include
  ${cmsis_core_SOURCE_DIR}/Include)
target_compile_definitions(st_hal PUBLIC USE_HAL_DRIVER ${ST_DEVICE_DEFINE})
target_compile_options(st_hal PUBLIC ${CPU_FLAGS} -ffunction-sections -fdata-sections)
# Vendor code: no warnings policy applied here.

# ---- firmware image --------------------------------------------------------
add_executable(cycler
  bsp/src/main.c
  bsp/src/board.c
  bsp/src/port_stm32.c
  bsp/src/stm32h7xx_it.c
  bsp/src/syscalls_min.c
  ${cmsis_device_h7_SOURCE_DIR}/Source/Templates/gcc/${ST_STARTUP_FILE})
target_link_libraries(cycler PRIVATE cycler_app st_hal cycler_warnings)
target_compile_options(cycler_app PRIVATE ${CPU_FLAGS} -ffunction-sections -fdata-sections)
target_compile_options(cycler PRIVATE ${CPU_FLAGS} -ffunction-sections -fdata-sections)
target_link_options(cycler PRIVATE
  ${CPU_FLAGS}
  -T${ST_LINKER_SCRIPT}
  --specs=nano.specs --specs=nosys.specs
  -Wl,--gc-sections
  -Wl,-Map=${CMAKE_BINARY_DIR}/cycler.map
  -Wl,--print-memory-usage)
set_target_properties(cycler PROPERTIES SUFFIX ".elf" LINK_DEPENDS ${ST_LINKER_SCRIPT})

add_custom_command(TARGET cycler POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:cycler> ${CMAKE_BINARY_DIR}/cycler.bin
  COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:cycler> ${CMAKE_BINARY_DIR}/cycler.hex
  COMMAND ${CMAKE_SIZE} $<TARGET_FILE:cycler>
  COMMENT "Creating .bin/.hex and printing size")
