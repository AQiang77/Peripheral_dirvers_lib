# peripheral_drivers_lib

English | [简体中文](readme_cn.md)

Peripheral Drivers Library (PDL) provides C++17 peripheral drivers and an [ESP-IDF port](port/esp_idf/). The board support package (BSP) configures pins, power, clocks and buses.

## MCU support

| MCU or platform           | Support status                | Requirements                                                                                                                          |
| ------------------------- | ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| ESP32 chips               | Individual targets unverified | Check the target's buses, peripherals, ESP-IDF dependencies and board wiring. Verify that the component builds for the target.        |
| Platforms outside ESP-IDF | No bundled port               | Implement the required [bus and delay interfaces](include/pdl/interfaces/) and check each driver's FreeRTOS and ESP-IDF dependencies. |

## Peripheral drivers

Each chip name links to its public header. The ILI9882 display and touch drivers use different interfaces and have separate entries.

| Category         | Chip or family                                                                                  | Interface      | Features                                                                                        |
| ---------------- | ----------------------------------------------------------------------------------------------- | -------------- | ----------------------------------------------------------------------------------------------- |
| Audio            | [ES7210](include/pdl/drivers/audio/es7210/es7210.hpp)                                           | I²C            | ADC configuration for one to four microphones and TDM mode                                      |
| Audio            | [ES8389](include/pdl/drivers/audio/es8389/es8389.hpp)                                           | I²C            | Codec sample settings, volume, mute and microphone gain                                         |
| Camera           | [OV2710](include/pdl/drivers/camera/ov2710/ov2710.hpp)                                          | SCCB (I²C)     | 720p or 1080p RAW10 output at 25 fps                                                            |
| Display          | [JD9365](include/pdl/drivers/display/jd9365/jd9365.hpp)                                         | MIPI DSI       | Panel initialization, mirroring, color inversion, sleep and wake                                |
| Display          | [JD9365DA](include/pdl/drivers/display/jd9365da/jd9365da.hpp)                                   | MIPI DSI       | Round panel initialization and control, including a BOE command sequence                        |
| Display          | [ILI9882](include/pdl/drivers/display/ili9882/ili9882.hpp)                                      | MIPI DSI       | Panel initialization and switching between active, sleep and low-power modes                    |
| Display          | [ST7796](include/pdl/drivers/display/st7796/st7796.hpp)                                         | MIPI DSI       | Initialization, mirroring, axis swap, color inversion and display on/off                        |
| Touch            | [GT911](include/pdl/drivers/touch/gt911/gt911.hpp)                                              | I²C            | Product ID, configuration version and up to five touch points                                   |
| Touch            | [Jadard](include/pdl/drivers/touch/jadard/jadard.hpp)                                           | I²C            | Resolution, edge touch detection and up to five touch points                                    |
| Touch            | [ILI9882](include/pdl/drivers/touch/ili9882/ili9882.hpp)                                        | I²C            | Up to ten touch points and power mode control                                                   |
| Touch            | [Hynitron CST series](include/pdl/drivers/touch/hyn_chip/hyn_chip.hpp)                          | I²C            | Eight protocol families. See the [model and feature list](src/drivers/touch/hyn_chip/README.md) |
| Battery charger  | [AXP517](include/pdl/drivers/charge/axp517/axp517.hpp)                                          | I²C            | Charge settings, input current limits, ADC readings and interrupt status                        |
| Power management | [SGM38121](include/pdl/drivers/power/sgm38121/sgm38121.hpp)                                     | I²C            | Voltage settings, channel control and power sequencing for four outputs                         |
| GPIO expander    | [XL9555](include/pdl/drivers/expand_io/xl9555.hpp)                                              | I²C            | Direction, input, output and change detection for 16 pins                                       |
| IMU              | [QMI8658C](include/pdl/drivers/sensor/qmi8658c/qmi8658c.hpp)                                    | I²C            | Three-axis acceleration, three-axis angular velocity and temperature                            |
| Magnetometer     | [QMC6309](include/pdl/drivers/sensor/qmc6309/qmc6309.hpp)                                       | I²C            | Three-axis magnetic field readings in raw counts and gauss                                      |
| Haptics          | [DRV2604, DRV2604L, DRV2605, DRV2605L, DRV2605X](include/pdl/drivers/motor/drv2605/drv2605.hpp) | I²C            | Waveform sequences, real-time playback, diagnostics and auto-calibration                        |
| GNSS             | [L76K](include/pdl/drivers/gps/l76k/l76k.hpp)                                                   | UART           | NMEA checksum validation and parsing of position, speed, time and satellite data                |
| Ethernet         | [IP101](include/pdl/drivers/eth/ip101/ip101.hpp)                                                | SMI (MDC/MDIO) | PHY identification, auto-negotiation, 10/100 Mbps link speed and duplex status                  |

## Hardware requirements

- **Display** The [build script](CMakeLists.txt) compiles the four display drivers only when `CONFIG_SOC_MIPI_DSI_SUPPORTED` is enabled. The I²C touch drivers build independently.
- **Camera** The OV2710 driver configures sensor registers over SCCB. Both image modes require a 24 MHz external clock and a single-lane 800 Mbps MIPI CSI receiver.
- **Audio** The ES7210 and ES8389 drivers configure registers over I²C. The BSP sets up the audio data channels and clocks.
- **Ethernet** The IP101 driver uses ESP-IDF's `esp_eth` API. The board must provide a compatible Ethernet MAC, RMII data lines, a management interface and a clock.
