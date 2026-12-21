cmake_minimum_required(VERSION 3.13)

# Main firmware. Drivers, graphics, fonts and test pages are shared with the
# diagnostic firmware and compiled from ../crowpanel_diag without changes.
set(PICO_BOARD pico CACHE STRING "Board type")
if(NOT DEFINED PICO_SDK_PATH AND NOT DEFINED ENV{PICO_SDK_PATH})
  foreach(p "${CMAKE_CURRENT_LIST_DIR}/../../deps/pico-sdk" "${CMAKE_CURRENT_LIST_DIR}/../../../pico-sdk")
    if(EXISTS "${p}/pico_sdk_init.cmake")
      get_filename_component(PICO_SDK_PATH "${p}" ABSOLUTE)
      break()
    endif()
  endforeach()
endif()
get_filename_component(DIAG "${CMAKE_CURRENT_LIST_DIR}/../crowpanel_diag" ABSOLUTE)
if(NOT EXISTS "${DIAG}/third_party/fatfs/ff.cpp")
  message(FATAL_ERROR "FatFs sources are missing. Run `make deps` in the repository root.")
endif()
include(${DIAG}/pico_sdk_import.cmake)

project(meshboy C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
pico_sdk_init()

include(${DIAG}/cmake/lang.cmake)

set(FW_NAME "MESHBOY")
set(FW_VERSION "0.2.0")

file(GLOB MAIN_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/src/*.c
     ${CMAKE_CURRENT_LIST_DIR}/src/core/*.c ${CMAKE_CURRENT_LIST_DIR}/src/hal/*.c
     ${CMAKE_CURRENT_LIST_DIR}/src/ui/*.c)

# Shared files. Not used from there: main.c, ui/app.c, ui/page_menu.c,
# ui/page_buttons.c and ui/page_game.c, which have their own version here.
set(SHARED
  report.c
  core/crc32.c core/utf8.c core/stats.c core/adkey.c core/touchcal.c core/sdcheck.c
  core/debounce.c core/results.c core/img_rle.c core/game.c core/gamekeys.c
  hal/spi_bus.c hal/lcd_ili9488.c hal/touch_xpt2046.c hal/sd_spi.c hal/persist.c
  hal/sysinfo.c hal/outputs.c hal/adc_sampler.c hal/boot_trace.c hal/usb_fix.c hal/fs_fatfs.cpp
  gfx/gfx.c gfx/font_unifont.c gfx/img_mascot_splash.c gfx/img_mascot_saver.c
  ui/ui.c ui/touch_input.c ui/splash.c ui/screensaver.c ui/page_status.c
  ui/page_display.c ui/page_touch.c ui/page_keyboard.c ui/page_sd.c ui/page_adkey.c
  ui/page_soak.c ui/page_results.c)
list(TRANSFORM SHARED PREPEND ${DIAG}/src/)

add_executable(meshboy ${MAIN_SRC} ${SHARED}
  ${DIAG}/third_party/fatfs/ff.cpp ${DIAG}/third_party/fatfs/ffunicode.cpp)

# src/ comes first: its config.h replaces the one of the diagnostic firmware
target_include_directories(meshboy PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}/src ${DIAG}/src ${DIAG}/src/hal ${DIAG}/third_party/fatfs
  ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_options(meshboy PRIVATE
  $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers>)
set_source_files_properties(${DIAG}/third_party/fatfs/ff.cpp ${DIAG}/third_party/fatfs/ffunicode.cpp
  PROPERTIES COMPILE_OPTIONS "-w")

target_compile_definitions(meshboy PRIVATE
  PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0
  PICO_STDIO_USB_STDOUT_TIMEOUT_US=20000
  PICO_STDIO_UART_DEFAULT_CRLF=1
  PICO_DEFAULT_UART=0
  PICO_DEFAULT_UART_TX_PIN=0
  PICO_DEFAULT_UART_RX_PIN=1
  PICO_DEFAULT_UART_BAUD_RATE=115200
  PICO_STACK_SIZE=0x1000
  PICO_NO_BI_PROGRAM_BUILD_DATE=1
  PICO_PANIC_FUNCTION=guard_panic               # src/hal/boot_guard.c
)

add_custom_target(build_info ALL
  COMMAND ${CMAKE_COMMAND}
    -DSRC_DIR=${CMAKE_CURRENT_LIST_DIR} -DDIAG=${DIAG}
    -DOUT=${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
    -DFW_NAME=${FW_NAME} -DFW_VERSION=${FW_VERSION}
    -DSDK_VERSION=${PICO_SDK_VERSION_STRING}
    "-DCOMPILER=${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}"
    -DBUILD_TYPE=${CMAKE_BUILD_TYPE} -DLANG=${MESHBOY_LANG}
    -P ${CMAKE_CURRENT_LIST_DIR}/cmake/gen_build_info.cmake
  BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
  COMMENT "Generating build_info.h")
add_dependencies(meshboy build_info)
meshboy_lang(meshboy)

target_link_libraries(meshboy
  pico_stdlib pico_unique_id pico_flash pico_bootrom pico_multicore
  hardware_spi hardware_adc hardware_pwm hardware_flash hardware_watchdog hardware_sync
  hardware_uart hardware_irq)

# hal/usb_fix.c (shared) goes in front of one function of TinyUSB
target_link_options(meshboy PRIVATE -Wl,--wrap=hw_endpoint_xfer_continue)
set_source_files_properties(${DIAG}/src/hal/usb_fix.c PROPERTIES INCLUDE_DIRECTORIES
  "${PICO_SDK_PATH}/lib/tinyusb/src/portable/raspberrypi/rp2040")

pico_enable_stdio_usb(meshboy 1)
pico_enable_stdio_uart(meshboy 1)
pico_set_program_name(meshboy "MESHBOY main firmware")
pico_set_program_version(meshboy "${FW_VERSION}")
pico_add_extra_outputs(meshboy)

add_custom_command(TARGET meshboy POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E sha256sum meshboy.uf2 > meshboy.uf2.sha256
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  COMMENT "Writing meshboy.uf2.sha256")
