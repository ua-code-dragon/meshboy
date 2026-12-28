# References

Links checked on 2026-12-20, those of the power supply on 2026-12-28. Copies hosted by someone other than the manufacturer
are marked as *mirror*.

## CrowPanel Pico HMI 3.5"

| Document | Link |
|---|---|
| Product wiki | <https://www.elecrow.com/wiki/CrowPanel_Pico_HMI_Display-3.5.html> |
| Vendor repository: schematic, PCB, datasheets, demo code, factory firmware | <https://github.com/Elecrow-RD/CrowPanel-Pico-Display-3.5-inch-480320> |
| Schematic and PCB at the revision we use | [Eagle_SCH&PCB @ d6c529b](https://github.com/Elecrow-RD/CrowPanel-Pico-Display-3.5-inch-480320/tree/d6c529b6b0ca12a16d2b7ee520c59cf6d689e1c8/Eagle_SCH%26PCB) |
| Schematic and PCB, archive | <https://www.elecrow.com/download/product/CrowPanel/PICO-HMI/DIS01135P/CrowPanel_Pico_Display-3.5_v1.0.zip> |
| Factory firmware, to return to the vendor demo | [factory_firmware @ d6c529b](https://github.com/Elecrow-RD/CrowPanel-Pico-Display-3.5-inch-480320/tree/d6c529b6b0ca12a16d2b7ee520c59cf6d689e1c8/factory_firmware) |
| Dimensions | <https://www.elecrow.com/download/product/CrowPanel/PICO-HMI/DIS01135P/3.5_inch_dimension_figure.zip> |
| Vendor course files | <https://github.com/Elecrow-RD/CrowPanel-Pico-Display-Course-File> |
| Seller page. Its pin table has mistakes, see [HARDWARE.md](HARDWARE.md#pins-on-the-j2-header) | <https://arduino.ua/prod7132-crowpanel-pico-display-3-5-inch-480320-hmi-module-tft-lcd-touchscreen-with-rp2040-support> |

### Controllers and chips

| Part | Document | Link |
|---|---|---|
| LCD panel, ILI9488 | Panel specification (Elecrow) | <https://www.elecrow.com/download/product/CrowPanel/PICO-HMI/DIS01135P/LCD_352326_Specification.pdf> |
| ILI9488 | Controller datasheet, *mirror* | <https://www.hpinfotech.ro/ILI9488.pdf> |
| XPT2046 | Touch controller datasheet (Elecrow) | <https://www.elecrow.com/download/product/CrowPanel/PICO-HMI/DIS09024P/XPT2046.pdf> |
| RP2040 | Datasheet | <https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf> |
| RP2040 | Hardware design guide | <https://datasheets.raspberrypi.com/rp2040/hardware-design-with-rp2040.pdf> |
| RP2040 | Specifications | <https://www.raspberrypi.com/products/rp2040/specifications/> |
| RP2040 | Documentation | <https://www.raspberrypi.com/documentation/microcontrollers/microcontroller-chips.html> |
| CH340 | USB-UART datasheet | <https://www.wch-ic.com/downloads/CH340DS1_PDF.html> |
| Winbond W25Q | Serial flash family | <https://www.winbond.com/hq/product/code-storage-flash-memory/serial-nor-flash/> |

## ThinkNode M2

| Document | Link |
|---|---|
| Product wiki. The address says NRF52840, but the page is about the ESP32-S3 M2 | <https://www.elecrow.com/wiki/ThinkNode-M2_Transceiver_Device%28Meshtastic%29_Power_By_NRF52840.html> |
| Datasheet | <https://www.elecrow.com/download/product/CIL13002M/ThinkNode_M2_Meshtastic_Signal_Transceiver_DataSheet.pdf> |
| User manual | <https://www.elecrow.com/download/product/CIL13002M/ThinkNode-M2_User_Manual.pdf> |
| Vendor repository: datasheet, manual, 3D model. No schematic is published there | <https://github.com/Elecrow-RD/ThinkNode-M2-Meshtastic-LoRa-Signal-Transceiver-Powered-By-ESP32-S3-with-1.3-OLED-Display> |
| Meshtastic page for ThinkNode devices | <https://meshtastic.org/docs/hardware/devices/elecrow/thinknode/> |
| Pin definitions in the Meshtastic firmware | <https://github.com/meshtastic/firmware/tree/master/variants/esp32s3/ELECROW-ThinkNode-M2> |
| Seller page | <https://arduino.ua/prod8037-thinknode-m2-meshtastic-lora-transiver-na-esp32-s3-z-1-3-oled-displem-ta-akymylyatorom-1000-mag> |

### Controllers and chips

| Part | Document | Link |
|---|---|---|
| ESP32-S3-WROOM-1 | Module datasheet | <https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf> |
| ESP32-S3 | Chip datasheet | <https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf> |
| ESP32-S3 | Technical reference manual | <https://www.espressif.com/sites/default/files/documentation/esp32-s3_technical_reference_manual_en.pdf> |
| SX1262 | Product page with datasheet | <https://www.semtech.com/products/wireless-rf/lora-connect/sx1262> |
| SH1106 | OLED controller datasheet, *mirror* | <https://ssd1306.readthedocs.io/en/1.5.0/_downloads/SH1106.pdf> |

## AD KEY module

| Document | Link |
|---|---|
| Keyestudio KS0466, reference model | <https://wiki.keyestudio.com/KS0466_Keyestudio_AD_KEY_Button_Module%28Black_and_Eco-friendly%29> |

## Power supply

| Part | Document | Link |
|---|---|---|
| FM5324HJ1 | Power-bank chip, Shenzhen Fuman (Superchip). Datasheet V1.0, 2023-11-30, in Chinese, *mirror*. The source of our numbers | <https://dfsimg2.hqewimg.com/group6/M00/02/F3/wKhk6WhSjc6AaXiFAA8Cx2nkUro031.pdf> |
| FM5324HJ1 | Seller page with the datasheet | <https://lcsc.com/product-detail/Battery-Management_Shenzhen-Fuman-Elec-FM5324HJ1_C29781275.html> |

## Meshtastic

| Document | Link |
|---|---|
| Client API: serial framing, protobuf messages | <https://meshtastic.org/docs/development/device/client-api/> |
| Serial module settings | <https://meshtastic.org/docs/configuration/module/serial/> |
| Port numbers, `PRIVATE_APP` | <https://meshtastic.org/docs/development/firmware/portnum/> |
| Channels | <https://meshtastic.org/docs/configuration/radio/channels/> |
| Device roles | <https://meshtastic.org/docs/configuration/radio/device/> |
| Position and GPS settings | <https://meshtastic.org/docs/configuration/radio/position/> |
| Radio settings: speeds, airtime limits | <https://meshtastic.org/docs/overview/radio-settings/> |
| Audio module, Codec2, 2.4 GHz only | <https://meshtastic.org/docs/configuration/module/audio/> |
| Python command line | <https://meshtastic.org/docs/software/python/cli/installation/> |
| Web flasher | <https://flasher.meshtastic.org/> |
| Firmware source | <https://github.com/meshtastic/firmware> |
| The version on our radios, 2.6.5.0d800b7 | <https://github.com/meshtastic/firmware/tree/0d800b7a22be675717f3d5cbff29e66234d88ffb> |
| Protobuf definitions | <https://github.com/meshtastic/protobufs> |

## Software and tools

| Tool or library | Link |
|---|---|
| Raspberry Pi Pico SDK 2.3.1 | <https://github.com/raspberrypi/pico-sdk/releases/tag/2.3.1> |
| TinyUSB: the start-up crash our `usb_fix.c` avoids | <https://github.com/hathach/tinyusb/pull/4684> |
| Pico C/C++ SDK manual | <https://datasheets.raspberrypi.com/pico/raspberry-pi-pico-c-sdk.pdf> |
| Getting started with Pico | <https://datasheets.raspberrypi.com/pico/getting-started-with-pico.pdf> |
| Pico examples | <https://github.com/raspberrypi/pico-examples> |
| Pico extension for VS Code | <https://www.raspberrypi.com/news/pico-vscode-extension/> |
| picotool | <https://github.com/raspberrypi/picotool> |
| TinyUSB | <https://github.com/hathach/tinyusb> |
| FatFs | <http://elm-chan.org/fsw/ff/> |
| arduino-pico 6.4.0, source of our FatFs copy | <https://github.com/earlephilhower/arduino-pico/tree/6.4.0/libraries/FatFS/src> |
| GNU Unifont | <https://unifoundry.com/unifont/> |
| Arduino_GFX, source of the Unifont data | <https://github.com/moononournation/Arduino_GFX> |
| TFT_eSPI, used by the vendor demo | <https://github.com/Bodmer/TFT_eSPI> |
| LVGL 8.3.3, used by the vendor demo | <https://github.com/lvgl/lvgl/tree/v8.3.3> |
| nanopb, candidate protobuf library | <https://github.com/nanopb/nanopb> |
| Arm GNU Toolchain | <https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads> |
| Arm GNU Toolchain in Homebrew | <https://formulae.brew.sh/cask/gcc-arm-embedded> |
| CMake | <https://cmake.org/download/> |
| ImageMagick | <https://imagemagick.org/> |
| Homebrew | <https://brew.sh> |

## Programme, university and inspiration

| Topic | Link |
|---|---|
| EPICS in IEEE | <https://epics.ieee.org/about/> |
| EPICS project of the IEEE Ukraine Section on electronic games for children in wartime. The IEEE student branch of Kyiv Polytechnic takes part | <https://epics.ieee.org/project/electronic-game-children-sets-for-psychological-sustainable-development-during-wartime-ukraine/> |
| Kyiv KPI | <https://kpi.ua/en> |
| Department of Electronic Engineering, Kyiv KPI | <https://ee.kpi.ua/> |
| Pip-Boy | <https://en.wikipedia.org/wiki/Pip-Boy> |
| Game Boy | <https://en.wikipedia.org/wiki/Game_Boy> |
