# Changelog

For the first release containing each driver, see the [driver table](readme.md#peripheral-drivers) or [中文驱动列表](readme_cn.md#外设驱动).

## [Unreleased]

### Added

- Driver release history and Git submodule instructions in both READMEs.

## [1.1.0] - 2026-12-24

**Upgrade note for XL9555** — `Xl9555::defaultI2cAddress` changed from `0x20` to `0x22`. If your board uses this constant, check the address pins and configure the board's actual address before testing.

### Added

- ADS1115 ADC, BME280 environmental sensor and TCA8418 keypad scanner drivers.
- AW21009 LED controller, WS2812 RGB LED and AW86224 haptic driver support.
- ESP-IDF RMT output for WS2812 and a MOSI-only SPI bus option.
- TG29 charge state and battery current direction reporting, charge voltage control and safety timer settings.

### Changed

- Exposed individual driver and logging options in `menuconfig`.
- Updated the default CO5300 initialization sequence to apply `Co5300Config::color_order`.

## [1.0.4] - 2026-12-21

### Added

- ES8311 audio codec, TG29 power management and CO5300 QSPI display drivers.
- IP101 component dependency for ESP-IDF 6.0 and later.

### Changed

- Made drivers opt-in through `PDL_DRIVER_*` symbols. When upgrading, select the required drivers in the BSP. Runtime logging also defaults to off.
- Updated QMI8658C initialization to enable INT2 and include the synchronous sampling bit in the configuration mask.

## [1.0.3] - 2026-12-17

### Added

- AXP517 `setPowerStatusAlertEnabled()` to control the TCPC power status alert and clear pending alerts when changing the mask.

## [1.0.2] - 2026-12-15

### Added

- AXP517 `setRbfetForceEnabled()` and `readRbfetForceEnabled()` for the RBFET force-enable bit.

### Fixed

- Excluded MIPI DSI panel sources on targets without `SOC_MIPI_DSI_SUPPORTED` and included the JD9365 command table on supported targets.

## [1.0.1] - 2026-11-17

### Added

- ST7796 MIPI DSI display and Hynitron CST touch drivers.
- L76K GNSS and IP101 Ethernet PHY drivers.
- UART device interface and ESP-IDF implementation.

## [1.0.0] - 2026-11-13

### Added

- C++17 driver library with ESP-IDF support for I²C, SPI, GPIO interrupts and delays.
- ES7210 and ES8389 audio drivers and the OV2710 camera driver.
- JD9365, JD9365DA and ILI9882 display drivers, plus GT911, Jadard and ILI9882 touch drivers.
- AXP517 charger, SGM38121 power management and XL9555 GPIO expander drivers.
- QMI8658C and QMC6309 sensor drivers and the DRV2605 family haptic driver.

[Unreleased]: https://github.com/AQiang77/Peripheral_dirvers_lib/compare/1.1.0...master
[1.1.0]: https://github.com/AQiang77/Peripheral_dirvers_lib/compare/1.0.4...1.1.0
[1.0.4]: https://github.com/AQiang77/Peripheral_dirvers_lib/compare/1.0.3...1.0.4
[1.0.3]: https://github.com/AQiang77/Peripheral_dirvers_lib/compare/1.0.2...1.0.3
[1.0.2]: https://github.com/AQiang77/Peripheral_dirvers_lib/compare/1.0.1...1.0.2
[1.0.1]: https://github.com/AQiang77/Peripheral_dirvers_lib/compare/1.0.0...1.0.1
[1.0.0]: https://github.com/AQiang77/Peripheral_dirvers_lib/tree/1.0.0
