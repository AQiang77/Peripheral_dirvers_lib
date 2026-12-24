# peripheral_drivers_lib

English | [简体中文](readme_cn.md)

Peripheral Drivers Library (PDL) provides C++17 peripheral drivers and an [ESP-IDF port](port/esp_idf/). The board support package (BSP) configures pins, power, clocks and buses.

## MCU support

| MCU or platform           | Support status                | Requirements                                                                                                                          |
| ------------------------- | ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| ESP32-S31 (LED drivers)   | Compiled with ESP-IDF 6.1.1   | AW21009 needs I²C and a delay provider. WS2812 supports RMT or dedicated SPI.                                       |
| Other ESP32 targets       | Individual targets unverified | Check the target's buses, peripherals, ESP-IDF dependencies and board wiring. Verify that the component builds for the target.        |
| Platforms outside ESP-IDF | No bundled port               | Implement the required [bus and delay interfaces](include/pdl/interfaces/) and check each driver's FreeRTOS and ESP-IDF dependencies. |

## Installation and version selection

Run these commands from the root of the ESP-IDF project's Git repository. The project pins a specific submodule commit. The `-b master` option selects the branch for `--remote` updates.

### Add the library to a new project

```bash
git submodule add -b master https://github.com/AQiang77/Peripheral_dirvers_lib.git components/Peripheral_dirvers_lib
git commit -m "Add peripheral drivers submodule" -- .gitmodules components/Peripheral_dirvers_lib
```

### Check out the version pinned by an existing project

Use `git clone --recurse-submodules` when cloning the parent project. If you already cloned it or switched project branches, run the following command to check out the recorded driver commit.

```bash
git submodule update --init --recursive -- components/Peripheral_dirvers_lib
```

### Switch driver versions

Save local changes in the submodule first. Check the [driver table](#peripheral-drivers) for the first release containing each driver and the [changelog](CHANGELOG.md) for upgrade notes. Choose one of the following options.

**Use a release tag** (here, `1.1.0`)

```bash
git -C components/Peripheral_dirvers_lib fetch origin --tags
git -C components/Peripheral_dirvers_lib switch --detach 1.1.0
```

**Update to the latest commit on the remote `master` branch**

```bash
git submodule update --remote -- components/Peripheral_dirvers_lib
```

Build and test the project, then record the new driver commit in the parent repository.

```bash
git submodule status -- components/Peripheral_dirvers_lib
git add -- components/Peripheral_dirvers_lib
git commit -m "Update peripheral drivers" -- components/Peripheral_dirvers_lib
```

Checking out a tag leaves the submodule in detached HEAD state. To develop drivers, create or switch to a branch in the submodule first. Push the driver commit before pushing the parent commit that references it.

## Peripheral drivers

**Since** identifies the first Git tag containing the driver source. Individual features may arrive later. For example, TG29 first shipped in `1.0.4` and gained charge state readout in `1.1.0`. Check the target MCU, ESP-IDF version and board wiring before use.

Each chip name links to its public header. The ILI9882 display and touch drivers use different interfaces and have separate entries.

| Category | Chip or family | Interface | Since | Features |
| --- | --- | --- | --- | --- |
| ADC | [ADS1115](include/pdl/drivers/adc/ads1115/ads1115.hpp) | I²C | `1.1.0` | Four-channel 16-bit differential or single-ended conversion, programmable range, rate and comparator |
| Audio | [ES7210](include/pdl/drivers/audio/es7210/es7210.hpp) | I²C | `1.0.0` | ADC configuration for one to four microphones and TDM mode |
| Audio | [ES8311](include/pdl/drivers/audio/es8311/es8311.hpp) | I²C | `1.0.4` | Sample settings, mute, volume and microphone gain |
| Audio | [ES8389](include/pdl/drivers/audio/es8389/es8389.hpp) | I²C | `1.0.0` | Codec sample settings, volume, mute and microphone gain |
| Camera | [OV2710](include/pdl/drivers/camera/ov2710/ov2710.hpp) | SCCB (I²C) | `1.0.0` | 720p or 1080p RAW10 output at 25 fps |
| Display | [CO5300](include/pdl/drivers/display/co5300/co5300.hpp) | QSPI | `1.0.4` | Panel initialization, display ID readout and brightness control |
| Display | [JD9365](include/pdl/drivers/display/jd9365/jd9365.hpp) | MIPI DSI | `1.0.0` | Panel initialization, mirroring, color inversion, sleep and wake |
| Display | [JD9365DA](include/pdl/drivers/display/jd9365da/jd9365da.hpp) | MIPI DSI | `1.0.0` | Round panel initialization and control, including a BOE command sequence |
| Display | [ILI9882](include/pdl/drivers/display/ili9882/ili9882.hpp) | MIPI DSI | `1.0.0` | Panel initialization and switching between active, sleep and low-power modes |
| Display | [ST7796](include/pdl/drivers/display/st7796/st7796.hpp) | MIPI DSI | `1.0.1` | Initialization, mirroring, axis swap, color inversion and display on/off |
| Touch | [GT911](include/pdl/drivers/touch/gt911/gt911.hpp) | I²C | `1.0.0` | Product ID, configuration version and up to five touch points |
| Touch | [Jadard](include/pdl/drivers/touch/jadard/jadard.hpp) | I²C | `1.0.0` | Resolution, edge touch detection and up to five touch points |
| Touch | [ILI9882](include/pdl/drivers/touch/ili9882/ili9882.hpp) | I²C | `1.0.0` | Up to ten touch points and power mode control |
| Touch | [Hynitron CST series](include/pdl/drivers/touch/hyn_chip/hyn_chip.hpp) | I²C | `1.0.1` | Eight protocol families. See the [model and feature list](src/drivers/touch/hyn_chip/README.md) |
| Battery charger | [AXP517](include/pdl/drivers/charge/axp517/axp517.hpp) | I²C | `1.0.0` | Charge settings, input current limits, ADC readings and interrupt status |
| Power management | [TG29](include/pdl/drivers/charge/tg29/tg29.hpp) | I²C | `1.0.4` | DCDC/LDO outputs, sleep and reset control, watchdog, ADC and interrupt status |
| Power management | [SGM38121](include/pdl/drivers/power/sgm38121/sgm38121.hpp) | I²C | `1.0.0` | Voltage settings, channel control and power sequencing for four outputs |
| GPIO expander | [XL9555](include/pdl/drivers/expand_io/xl9555.hpp) | I²C | `1.0.0` | Direction, input, output and change detection for 16 pins |
| Keypad scanner | [TCA8418](include/pdl/drivers/keypad_scan/tca8418/tca8418.hpp) | I²C | `1.1.0` | Up to 8 × 10 keys, press/release FIFO, key interrupts and column masking |
| LED | [AW21009](include/pdl/drivers/led/aw21009/aw21009.hpp) | I²C | `1.1.0` | Up to nine 12-bit PWM channels, individual and group brightness, global current and channel scaling |
| LED | [WS2812](include/pdl/drivers/led/ws2812/ws2812.hpp) | RMT or SPI | `1.1.0` | Buffered RGB pixels, brightness scaling, fill, refresh and immediate clear at 800 kbit/s |
| IMU | [QMI8658C](include/pdl/drivers/sensor/qmi8658c/qmi8658c.hpp) | I²C | `1.0.0` | Three-axis acceleration, three-axis angular velocity and temperature |
| Magnetometer | [QMC6309](include/pdl/drivers/sensor/qmc6309/qmc6309.hpp) | I²C | `1.0.0` | Three-axis magnetic field readings in raw counts and gauss |
| Environmental sensor | [BME280](include/pdl/drivers/sensor/bme280/bme280.hpp) | I²C | `1.1.0` | Temperature, pressure and relative humidity with Bosch calibration compensation |
| Haptics | [DRV2604, DRV2604L, DRV2605, DRV2605L, DRV2605X](include/pdl/drivers/motor/drv2605/drv2605.hpp) | I²C | `1.0.0` | Waveform sequences, real-time playback, diagnostics and auto-calibration |
| Haptics | [AW86224](include/pdl/drivers/motor/aw86224/aw86224.hpp) | I²C | `1.1.0` | RAM and RTP playback, continuous vibration, F0 calibration, resistance and battery measurements |
| GNSS | [L76K](include/pdl/drivers/gps/l76k/l76k.hpp) | UART | `1.0.1` | NMEA checksum validation and parsing of position, speed, time and satellite data |
| Ethernet | [IP101](include/pdl/drivers/eth/ip101/ip101.hpp) | SMI (MDC/MDIO) | `1.0.1` | PHY identification, auto-negotiation, 10/100 Mbps link speed and duplex status |

## Selecting drivers

Since `1.0.4`, optional drivers are disabled by default. In `1.1.0`, open
`idf.py menuconfig` and find `Peripheral Drivers Library -> Driver selection`,
or press `/` to search for a specific `PDL_DRIVER_*` symbol. If your BSP provides
`BSP_DRIVER_*` options, it can also select the corresponding drivers.
The build includes only the enabled optional drivers.

For example, to keep only the CO5300 display and GT911 touch drivers, add these
settings to `sdkconfig.defaults`:

```text
CONFIG_PDL_DRIVER_ADC_ADS1115=n
CONFIG_PDL_DRIVER_DISPLAY_CO5300=y
CONFIG_PDL_DRIVER_TOUCH_GT911=y
CONFIG_PDL_DRIVER_AUDIO_ES7210=n
CONFIG_PDL_DRIVER_AUDIO_ES8311=n
CONFIG_PDL_DRIVER_AUDIO_ES8389=n
CONFIG_PDL_DRIVER_CAMERA_OV2710=n
CONFIG_PDL_DRIVER_CHARGE_AXP517=n
CONFIG_PDL_DRIVER_CHARGE_TG29=n
CONFIG_PDL_DRIVER_DISPLAY_JD9365=n
CONFIG_PDL_DRIVER_DISPLAY_JD9365DA=n
CONFIG_PDL_DRIVER_DISPLAY_ILI9882=n
CONFIG_PDL_DRIVER_DISPLAY_ST7796=n
CONFIG_PDL_DRIVER_ETH_IP101=n
CONFIG_PDL_DRIVER_EXPAND_IO_XL9555=n
CONFIG_PDL_DRIVER_GPS_L76K=n
CONFIG_PDL_DRIVER_KEYPAD_SCAN_TCA8418=n
CONFIG_PDL_DRIVER_LED_AW21009=n
CONFIG_PDL_DRIVER_LED_WS2812=n
CONFIG_PDL_DRIVER_MOTOR_DRV2605=n
CONFIG_PDL_DRIVER_MOTOR_AW86224=n
CONFIG_PDL_DRIVER_POWER_SGM38121=n
CONFIG_PDL_DRIVER_SENSOR_QMI8658C=n
CONFIG_PDL_DRIVER_SENSOR_QMC6309=n
CONFIG_PDL_DRIVER_SENSOR_BME280=n
CONFIG_PDL_DRIVER_TOUCH_HYN_CHIP=n
CONFIG_PDL_DRIVER_TOUCH_ILI9882=n
CONFIG_PDL_DRIVER_TOUCH_JADARD=n
```

MIPI DSI display drivers also require `SOC_MIPI_DSI_SUPPORTED`. They are hidden
from the configuration menu and omitted from the build on targets without MIPI
DSI support.

## Hardware requirements

- **AW21009** The BSP controls EN and selects the strapped address (0x20, 0x21, 0x24 or 0x25). The default global current code is zero. Choose a safe nonzero value for the board before lighting LEDs.
- **WS2812** With ESP-IDF `Ws2812Rmt` and `PulseBuffer`, allow 3 GRB bytes per pixel and 300 µs low after each frame. Alternatively use dedicated 8 MHz SPI, mode 0, MSB first, no CS. Connect only MOSI to DIN with compatible logic levels. Set `SpiBus::Config::mosi_only` to `true` in the ESP-IDF adapter and leave SCLK unassigned. Allow one uninterrupted transfer of `600 + 30 × pixel count` bytes including 300 µs of low level at each end.
- **ADC** The ADS1115 driver uses the injected I²C transport and delay interface. The BSP selects the ADDR-pin address, SDA/SCL pins and electrical pull-ups. The 8 SPS single-conversion rate needs a timeout longer than 125 ms.
- **AW86224** The BSP must provide power enable, hardware reset and the I²C bus. Load a product waveform through the driver before using RAM playback.
- **Display** The [build script](CMakeLists.txt) compiles the four MIPI display drivers only when `CONFIG_SOC_MIPI_DSI_SUPPORTED` is enabled. The CO5300 QSPI display and I²C touch drivers build independently.
- **Camera** The OV2710 driver configures sensor registers over SCCB. Both image modes require a 24 MHz external clock and a single-lane 800 Mbps MIPI CSI receiver.
- **Audio** The ES7210, ES8311 and ES8389 drivers configure registers over I²C. The BSP sets up the audio data channels and clocks.
- **Ethernet** The IP101 driver uses ESP-IDF's `esp_eth` API. The board must provide a compatible Ethernet MAC, RMII data lines, a management interface and a clock. With ESP-IDF 6.0 or newer, the component manager also resolves Espressif's `espressif/ip101` package for the SDK's split IP101 header. ESP-IDF 5.x keeps using the legacy `esp_eth_phy.h` declarations.
