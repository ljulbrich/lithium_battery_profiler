cmake_minimum_required(VERSION 3.21)

# One project, two build modes:
#   cross build (toolchain file set)  -> STM32H7 firmware image
#   native build (no toolchain file)  -> host unit tests for the portable app layer
project(lithium_cycler_fw LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# ---- portable application layer (no HAL, no hardware) ----------------------
add_library(cycler_warnings INTERFACE)
if(MSVC)
  target_compile_options(cycler_warnings INTERFACE /W4)
else()
  target_compile_options(cycler_warnings INTERFACE
    -Wall -Wextra -Wshadow -Wdouble-promotion -Wformat=2 -Wundef)
endif()

add_library(cycler_app STATIC
  app/src/coulomb.c
  app/src/cycler_sm.c
  app/src/profile.c
  app/src/safety.c
  app/src/supervisor.c)
target_include_directories(cycler_app PUBLIC app/inc)
target_link_libraries(cycler_app PRIVATE cycler_warnings)

if(CMAKE_CROSSCOMPILING)
  include(cmake/stm32h7.cmake)
else()
  enable_testing()
  add_executable(unit_tests tests/test_main.c)
  target_link_libraries(unit_tests PRIVATE cycler_app cycler_warnings)
  add_test(NAME unit_tests COMMAND unit_tests)
endif()
