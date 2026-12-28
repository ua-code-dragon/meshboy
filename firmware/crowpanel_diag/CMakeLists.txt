cmake_minimum_required(VERSION 3.13)

# Board: the vendor builds the CrowPanel firmware as "Raspberry Pi Pico" with
# 2 MB flash (CrowPanel repo select-board.png); use the same SDK board config.
set(PICO_BOARD pico CACHE STRING "Board type")
# Pico SDK: PICO_SDK_PATH if set, else deps/pico-sdk (`make deps`), else a copy
# next to the repository.
if(NOT DEFINED PICO_SDK_PATH AND NOT DEFINED ENV{PICO_SDK_PATH})
  foreach(p "${CMAKE_CURRENT_LIST_DIR}/../../deps/pico-sdk" "${CMAKE_CURRENT_LIST_DIR}/../../../pico-sdk")
    if(EXISTS "${p}/pico_sdk_init.cmake")
      get_filename_component(PICO_SDK_PATH "${p}" ABSOLUTE)
      break()
    endif()
  endforeach()
endif()
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/third_party/fatfs/ff.cpp")
  message(FATAL_ERROR "FatFs sources are missing. Run `make deps` in the repository root.")
endif()
include(pico_sdk_import.cmake)

project(meshboy_diag C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

pico_sdk_init()

include(cmake/lang.cmake)

set(FW_NAME "MESHBOY-DIAG")
set(FW_VERSION "0.1.0")

add_executable(meshboy_diag
  src/main.c
  src/report.c
  src/core/crc32.c src/core/utf8.c src/core/stats.c src/core/adkey.c
  src/core/touchcal.c src/core/sdcheck.c src/core/debounce.c src/core/results.c
  src/core/img_rle.c src/core/game.c src/core/gamekeys.c
  src/hal/spi_bus.c src/hal/lcd_ili9488.c src/hal/touch_xpt2046.c src/hal/sd_spi.c
  src/hal/persist.c src/hal/sysinfo.c src/hal/outputs.c src/hal/adc_sampler.c
  src/hal/boot_trace.c src/hal/usb_fix.c
  src/hal/fs_fatfs.cpp
  src/gfx/gfx.c src/gfx/font_unifont.c src/gfx/img_mascot_splash.c src/gfx/img_mascot_saver.c
  src/ui/ui.c src/ui/touch_input.c src/ui/app.c src/ui/splash.c src/ui/screensaver.c
  src/ui/page_menu.c src/ui/page_status.c src/ui/page_display.c src/ui/page_touch.c
  src/ui/page_keyboard.c src/ui/page_sd.c src/ui/page_buttons.c src/ui/page_adkey.c
  src/ui/page_soak.c src/ui/page_results.c src/ui/page_game.c
  third_party/fatfs/ff.cpp third_party/fatfs/ffunicode.cpp
)

target_include_directories(meshboy_diag PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}/src
  ${CMAKE_CURRENT_LIST_DIR}/src/hal
  ${CMAKE_CURRENT_LIST_DIR}/third_party/fatfs
  ${CMAKE_CURRENT_BINARY_DIR}/generated)

target_compile_options(meshboy_diag PRIVATE
  $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers>)
set_source_files_properties(third_party/fatfs/ff.cpp third_party/fatfs/ffunicode.cpp
  PROPERTIES COMPILE_OPTIONS "-w")

target_compile_definitions(meshboy_diag PRIVATE
  PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0      # never wait for a USB host
  PICO_STDIO_USB_STDOUT_TIMEOUT_US=20000        # bounded blocking if host stalls
  PICO_STDIO_UART_DEFAULT_CRLF=1
  PICO_DEFAULT_UART=0
  PICO_DEFAULT_UART_TX_PIN=0
  PICO_DEFAULT_UART_RX_PIN=1
  PICO_DEFAULT_UART_BAUD_RATE=115200
  PICO_STACK_SIZE=0x1000
  PICO_NO_BI_PROGRAM_BUILD_DATE=1               # reproducible UF2 (no __DATE__)
)

# Generated build ID (content hash of the sources)
add_custom_target(build_info ALL
  COMMAND ${CMAKE_COMMAND}
    -DSRC_DIR=${CMAKE_CURRENT_LIST_DIR}
    -DOUT=${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
    -DFW_NAME=${FW_NAME} -DFW_VERSION=${FW_VERSION}
    -DSDK_VERSION=${PICO_SDK_VERSION_STRING}
    "-DCOMPILER=${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}"
    -DBUILD_TYPE=${CMAKE_BUILD_TYPE} -DLANG=${MESHBOY_LANG}
    -P ${CMAKE_CURRENT_LIST_DIR}/cmake/gen_build_info.cmake
  BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
  COMMENT "Generating build_info.h")
add_dependencies(meshboy_diag build_info)
meshboy_lang(meshboy_diag)

target_link_libraries(meshboy_diag
  pico_stdlib pico_unique_id pico_flash pico_bootrom
  hardware_spi hardware_adc hardware_pwm hardware_flash hardware_watchdog hardware_sync)

# src/hal/usb_fix.c goes in front of one function of TinyUSB
target_link_options(meshboy_diag PRIVATE -Wl,--wrap=hw_endpoint_xfer_continue)
set_source_files_properties(src/hal/usb_fix.c PROPERTIES INCLUDE_DIRECTORIES
  "${PICO_SDK_PATH}/lib/tinyusb/src/portable/raspberrypi/rp2040")

pico_enable_stdio_usb(meshboy_diag 1)
pico_enable_stdio_uart(meshboy_diag 1)
pico_set_program_name(meshboy_diag "MESHBOY-DIAG CrowPanel 3.5 acceptance firmware")
pico_set_program_version(meshboy_diag "${FW_VERSION}")
pico_add_extra_outputs(meshboy_diag)

# SHA-256 of the UF2 next to it
add_custom_command(TARGET meshboy_diag POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E sha256sum meshboy_diag.uf2 > meshboy_diag.uf2.sha256
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  COMMENT "Writing meshboy_diag.uf2.sha256")
