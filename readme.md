# peripheral_drivers_lib

## L76K GNSS UART

`pdl::gps::L76k` parses checksum-validated RMC, GGA, GSA, GSV, VTG, GLL and
ZDA records using an injected `pdl::UartDevice`. The ESP-IDF UART adapter owns
the configured UART driver; board pins and the polling task belong to the BSP.
See [the L76K guide](src/drivers/gps/l76k/README.md) for units, validity rules,
baud switching, complete initialization/read/teardown and host tests.

## IP101 Ethernet PHY

`pdl::eth::newIp101Phy()` creates an ESP-IDF `esp_eth_phy_t` for installation
with `esp_eth_driver_install()`. It validates IP101 identity, decodes 10/100M
half/full-duplex link transitions and reports partner pause capability, while
reusing ESP-IDF's IEEE 802.3 reset, power and autonegotiation operations.
The BSP supplies MAC/MDIO/RMII wiring, clock, reset pin and PHY address.
See [the IP101 guide](src/drivers/eth/ip101/README.md) for construction,
error handling, teardown, reference provenance and supported behavior.

## ST7796 MIPI-DSI display

`St7796Config` and `newSt7796Panel()` extend the ESP-IDF DPI panel with ST7796
reset, initialization, mirror, axis swap, color inversion and display on/off
commands. The caller provides the DSI bus, DBI IO, DPI timing and a nonempty
module command sequence. The opt-in `st7796TConnection222x480InitSequence()`
contains the previous board project's 222x480 module profile. See
[the ST7796 guide](src/drivers/display/st7796/README.md) for a complete setup
and teardown example, ownership rules, and the reference B9 length correction
that still needs hardware confirmation.

## HYN touch controllers

`pdl::touch::HynChip` ports all eight runtime protocol families from the supplied
Hynitron ESP32 reference: CST3xx, CST3240, CST66xx, CST36xxES, CST7xx, CST8xxT,
CST92xx and CST226SE/8922. It uses injected `I2cDevice` and `Delay` interfaces;
the BSP owns reset, startup timing, INT and coordinate orientation.

See [HYN driver documentation](src/drivers/touch/hyn_chip/README.md) for the
family/address table, exact-ID configuration, API example, error semantics and
feature limitations. A complete ESP-IDF consumer is in `examples/hyn_touch`.

## Runtime logging

Use the level-specific macros inside a driver to automatically include the
log level, source file, and line number:

```cpp
#include <pdl/core/log.hpp>

PDL_LOGD("Register value: 0x%02X", value);
PDL_LOGI("AXP517 ID: 0x%04X", static_cast<unsigned int>(id));
PDL_LOGW("AXP517 is already initialized");
PDL_LOGE("AXP517 communication failed: %s", pdl::statusName(status));
```

The default sink writes to stdout in this format:

```text
[I][axp517.cpp][96]+AXP517 ID: 0x1F3A
```

The available level tags are `[D]` (debug), `[I]` (info), `[W]` (warning),
and `[E]` (error). The configured level is a compile-time threshold:

| Selected level | Compiled messages |
| --- | --- |
| Error | E |
| Warning | E, W |
| Info | E, W, I |
| Debug | E, W, I, D |

`PDL_LOG(...)` remains available as an alias of `PDL_LOGI(...)`.

Logging is enabled at Info level by default. Its master switch and level are
configured in `menuconfig` under `Component config > Peripheral Drivers
Library`. Disabled messages and their arguments are compiled out.

A platform or application can replace the output sink during startup:

```cpp
pdl::log::setSink(myLogSink);
```

Pass `nullptr` to restore the default stdout sink. A message is limited to 255
characters; longer messages are truncated.

## ES8389 audio codec

`Es8389` implements the codec register protocol directly and does not depend
on `espressif__esp_codec_dev`. The generic driver owns only its I2C transport.
The BSP remains responsible for I2S channels, MCLK/BCLK/LRCK pins, external
power-amplifier control, and codec power/reset wiring.

```cpp
#include <pdl/drivers/audio/es8389/es8389.hpp>
#include <pdl/ports/esp_idf/task_delay.hpp>

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::audio::Es8389::defaultI2cAddress,
    pdl::audio::Es8389::defaultI2cFrequencyHz);
pdl::esp_idf::TaskDelay delay;
pdl::audio::Es8389 codec(transport, delay);

pdl::audio::Es8389Config config{};
config.master_mode = false;
config.use_mclk = true;
status = codec.initialize(config);

pdl::audio::Es8389SampleConfig sample{};
sample.sample_rate_hz = 48000;
sample.word_length = pdl::audio::Es8389WordLength::bits16;
sample.format = pdl::audio::Es8389SerialFormat::i2s;
sample.mclk_frequency_hz = 12288000;
status = codec.configureSample(sample);
status = codec.setVolumeDb(-12.0F);
status = codec.setMicrophoneGain(
    pdl::audio::Es8389MicrophoneGain::db21_5);
status = codec.setEnabled(true);
```

For an external MCLK, setting `mclk_frequency_hz` selects an exact entry from
the original ES8389 clock table. Leave it zero to preserve the initialized
clock coefficients and configure only word length and serial format. When
`use_mclk` is false, `configureSample()` derives the clock input from sample
rate, word length, and `no_dac_reference`, then requires that combination to
exist in the table. Unsupported combinations return `Status::unsupported`.

## ES7210 microphone ADC

`Es7210` is a portable four-channel ADC driver. The transport address is the
7-bit value `0x40` (the ES7210 documentation calls the same address `0x80` in
8-bit write-address form), using the reference control layer's conservative
100 kHz default. Select one to four inputs during initialization; three or four
selected microphones automatically enable the codec's TDM mode.

```cpp
#include <pdl/drivers/audio/es7210/es7210.hpp>
#include <pdl/ports/esp_idf/i2c_device.hpp>

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::audio::Es7210::defaultI2cAddress,
    pdl::audio::Es7210::defaultI2cFrequencyHz);
pdl::audio::Es7210 adc(transport);

pdl::audio::Es7210Config config{};
config.microphones = pdl::audio::Es7210Microphone::mic1 |
                     pdl::audio::Es7210Microphone::mic2;

status = adc.initialize(config);
if (pdl::isOk(status)) {
    pdl::audio::Es7210SampleConfig sample{};
    sample.sample_rate_hz = 48000;
    sample.word_length = pdl::audio::Es7210WordLength::bits16;
    status = adc.configureSample(sample);
}
if (pdl::isOk(status))
    status = adc.setEnabled(true);

// Capture through the platform I2S peripheral here.

if (adc.isEnabled())
    status = adc.setEnabled(false);
if (adc.isInitialized())
    status = adc.deinitialize();
```

In master mode, `sample_rate_hz * mclk_divider` must match one of the clock
coefficient pairs supported by the reference driver. Slave mode takes its
clocks from the external I2S controller. The ES7210 register map used by the
reference driver does not expose a chip-ID register, so initialization verifies
bus communication and register programming but cannot distinguish another
device responding at the same address. Reset/power GPIOs and the I2S peripheral
remain the responsibility of the BSP or application.

## AXP517 common operations

After `initialize()`, enable the required functions and configure limits for
the actual battery and board design:

```cpp
status = axp517.setAdcChannels(pdl::charge::Axp517::adcAll);
status = axp517.setFuelGaugeEnabled(true);
status = axp517.setBatteryDetectionEnabled(true);
status = axp517.setInputCurrentLimitMa(1500);
status = axp517.setInputVoltageLimitMv(4600);
status = axp517.setChargeVoltageMv(4200);
status = axp517.setChargeCurrentMa(512);
status = axp517.setChargerEnabled(true);
```

Read the commonly displayed battery data as follows:

```cpp
std::uint8_t battery_percent{};
std::uint16_t battery_mv{};
std::int16_t battery_ma{};
pdl::charge::Axp517PowerStatus power{};

status = axp517.readBatteryPercentage(battery_percent);
status = axp517.readBatteryVoltageMv(battery_mv);
status = axp517.readBatteryCurrentMa(battery_ma);
status = axp517.readPowerStatus(power);
```

`readModuleEnableStatus()` reads REG19H without changing power configuration.
The returned `Axp517ModuleEnableStatus` includes `raw_config`, `boost_enabled`,
`buck_enabled`, `charger_enabled`, and `charge_led_enabled`. These are enable
bits, not confirmation that a converter is actively operating. In AXP517 V1.0,
BOOST enable is REG19H[4]; operating conditions are described in section 6.7.
The output remains unchanged on read failure.

Check every returned `Status`. Configuration values are device-specific;
review the ranges documented in `axp517.hpp` and the battery specification
before enabling charging. `enterShipMode()` may power the board off
immediately.

CHGLED has independent enable, output-type, display-mode and CFG-state
controls. AXP517 V1.0 section 6.16.2.30 assigns the output type to REG30H[7]
(0 = open drain, 1 = push-pull); REG30H[6] enables register-controlled breathing
in mode 011. For example, force the pin low in CFG mode:

```cpp
using namespace pdl::charge;

status = axp517.setChargeLedOutputType(Axp517ChargeLedOutputType::open_drain);
if (pdl::isOk(status))
    status = axp517.setChargeLedCfgState(Axp517ChargeLedCfgState::drive_low);
if (pdl::isOk(status))
    status = axp517.setChargeLedMode(Axp517ChargeLedMode::cfg);
if (pdl::isOk(status))
    status = axp517.setChargeLedEnabled(true);

Axp517ChargeLedConfig led{};
if (pdl::isOk(status))
    status = axp517.readChargeLedConfig(led);
// Check status before using led.enabled/output_type/mode/cfg_state.
```

`type_a`, `type_b` and `charger_controlled_breathing` delegate the LED
waveform to the charger. CFG states include high impedance, 1 Hz/4 Hz blinking,
drive low and drive high; drive high requires push-pull output. The CFG-state
setter updates only REG30H[5:3], so select `cfg` mode separately. Each setting
also has an individual `readChargeLed*` getter. These getters read configuration,
not the instantaneous pin level or charger fault cause. Reserved mode/state
encodings return `unknown`; setters reject reserved encodings.

`register_controlled_breathing` selects mode 011. The timing/brightness fields
in REG32H..REG38H are not exposed here because their bit definitions were not
provided; selecting the mode preserves those registers and the output type.

## XL9555 GPIO expansion

XL9555 exposes 16 pins numbered 0 through 15. Pins 0..7 map to P0_0..P0_7,
and pins 8..15 map to P1_0..P1_7. A typical configuration is:

```cpp
pdl::expand_io::Xl9555 xl9555(transport);
status = xl9555.initialize();
status = xl9555.setPinMode(0, pdl::expand_io::Xl9555PinMode::output);
status = xl9555.writePin(0, true);
status = xl9555.setPinMode(8, pdl::expand_io::Xl9555PinMode::input);

bool input_high{};
status = xl9555.readPin(8, input_high);

status = xl9555.setAllPinModes(pdl::expand_io::Xl9555PinMode::output);
status = xl9555.writeAllOutputs(true);
status = xl9555.writeAllOutputs(false);
```

The chip has one open-drain INT output and no per-pin hardware interrupt mask.
`configureInterrupts()` establishes a software mask and input baseline;
`readInterruptStatus()` reads both input ports, clears the hardware interrupt,
and reports the masked pins that changed. The application is responsible for
configuring the MCU GPIO and ISR connected to XL9555 INT.

On ESP-IDF, the reusable `GpioInterrupt` helper configures an MCU-side GPIO and
registers its ISR handler. It can be used by XL9555 or any other peripheral
with an INT, IRQ, ALERT, or DRDY signal:

```cpp
#include <pdl/ports/esp_idf/gpio_interrupt.hpp>

void IRAM_ATTR xl9555Isr(void *task_handle)
{
    // Notify a task here. Do not access I2C from this ISR.
}

pdl::esp_idf::GpioInterrupt interrupt;
pdl::esp_idf::GpioInterrupt::Config config{};
config.gpio = GPIO_NUM_10;
config.trigger = GPIO_INTR_NEGEDGE;
config.enable_internal_pullup = true;
status = interrupt.initialize(config, xl9555Isr, task_handle);
```

The notified task calls `readInterruptStatus()` to read changed pins and clear
the XL9555 interrupt. `enable()`, `disable()`, `setTrigger()`, `readLevel()`,
and `deinitialize()` are available for lifecycle control. Trigger polarity and
pull resistors are selected per peripheral. The ISR service is a global ESP-IDF
resource; the helper installs it when needed and never uninstalls it, so it
does not disrupt interrupt handlers owned by other components.

## JD9365 MIPI-DSI display

`newJd9365Panel()` wraps an ESP-IDF MIPI DPI panel with JD9365 reset,
initialization, mirror, inversion, display on/off, and sleep operations. The
panel-specific command table is intentionally separate from the generic
driver. The built-in sequence returned by `jd9365BoardInitSequence()` targets
the standard IVO panel. Board
components, such as `t_panel_p4_standard`, keep their command data privately
and assign it to `Jd9365Config::init_sequence`. All payload storage must remain
valid until `esp_lcd_panel_init()` finishes.

## JD9365DA round display and GT911 touch

`newJd9365daPanel()` is an independent ESP-IDF DPI wrapper under
`display/jd9365da`, with its own command types and implementation. Pass a
nonempty `Jd9365daConfig::init_sequence`; the opt-in
`jd9365daBoeRoundInitSequence()` contains all 197 active commands from the
supplied BOE AV040YNU-N80-1QP01QP1 / JD9365DA-H3 reference table, including
the 120 ms sleep-out and 5 ms display-on delays. It does not include or call
the JD9365 driver. The round BSP owns module timing, power, reset and DSI IO.
Command storage must outlive the panel; delete the panel before its IO/bus.

```cpp
#include <pdl/drivers/display/jd9365da/jd9365da.hpp>

pdl::display::Jd9365daConfig config{};
config.dsi_bus = dsi_bus; // Caller-created bus, two lanes, 500 Mbps.
config.dpi_config = &dpi_config; // BSP: 720x720 RGB565, 36 MHz.
config.init_sequence = pdl::display::jd9365daBoeRoundInitSequence();
esp_lcd_panel_handle_t panel{};
ESP_ERROR_CHECK(pdl::display::newJd9365daPanel(io, config, &panel));
// BSP performs the hardware reset before initialization.
ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
// Draw with esp_lcd_panel_draw_bitmap().
ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, false));
ESP_ERROR_CHECK(esp_lcd_panel_del(panel));
```

`Gt911Touch` is a portable I2C driver under `touch/gt911`. It implements
16-bit big-endian register addresses with repeated-start reads, three-digit
ASCII product ID validation (`911`), config-version reads, and up to five
contacts decoded from eight-byte little-endian records. `strength` retains
all 16 bits. A ready report is cleared by writing zero to 0x814E; failed
reads/clears leave the output unchanged. `busy` means no fresh report, while
`ok` with zero contacts means release. Key-only reports return `unsupported`.

```cpp
#include <pdl/drivers/touch/gt911/gt911.hpp>
#include <pdl/ports/esp_idf/i2c_device.hpp>

// bus is already initialized. BSP has selected 0x5D with INT low during
// reset release and completed the startup delay (INT high selects 0x14).
pdl::esp_idf::I2cDevice transport(
    bus, pdl::touch::Gt911Touch::defaultI2cAddress,
    pdl::touch::Gt911Touch::defaultI2cFrequencyHz);
pdl::touch::Gt911Touch touch(transport);
pdl::Status status = touch.initialize();
if (pdl::isOk(status)) {
    pdl::touch::Gt911TouchData report{};
    status = touch.readTouchData(report);
    if (pdl::isOk(status)) {
        // Consume report.finger_count and report.points.
    } else if (status != pdl::Status::busy) {
        // Handle the bus/protocol error.
    }
    status = touch.deinitialize();
    // Check status before releasing transport and bus.
}
```

Protocol evidence is the supplied `esp_lcd_touch_gt911.c/.h` and the old
board's `touch_gt911.c`: addresses 0x5D/0x14, 100 kHz, reset delays
10/2/10/50 ms. No separate datasheet revision was supplied. GPIO reset and
INT selection remain in the BSP. Software reset, button input, configuration
upload and sleep/wake are intentionally omitted because they need additional
protocol or board handling. The display reference supplies no expected LCD
ID bytes, so display ID is logged without an invented identity check.

The round BSP consumer is `main/examples/lcd_touch`; run
`.\build.ps1 -HardwareVersion round -Example lcd_touch` from the project.

## Jadard touch controller

`JadardTouch` implements the controller protocol independently of board
wiring. Construct it with an initialized bus-backed `I2cDevice`; the driver
owns registration and removal of that I2C device, but it does not control a
reset pin or MCU interrupt pin:

```cpp
#include <pdl/drivers/touch/jadard/jadard.hpp>

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::touch::JadardTouch::defaultI2cAddress,
    pdl::touch::JadardTouch::defaultI2cFrequencyHz);
pdl::touch::JadardTouch touch(transport);

status = touch.initialize();

pdl::touch::JadardTouchData data{};
status = touch.readTouchData(data);
for (std::uint8_t index = 0; index < data.finger_count; ++index) {
    const auto &point = data.points[index];
    // Use point.x, point.y, and point.strength here.
}
```

The driver also exposes chip ID, firmware version, resolution, and software
reset operations. A successful report with `finger_count == 0` means that no
touch is active. `edge_touch` reports the controller's edge-event sentinel.

Board components are responsible for the hardware reset sequence and IRQ
wiring. `t_panel_p4_standard` provides `initializeTouch()`,
`initializeTouchInterrupt()`, and `touchController()` for its XL9555 P0_4
reset signal and GPIO6 interrupt connection.

## ILI9882 display and touch controllers

`Ili9882Config` and `newIli9882Panel()` provide the HD0549S001 ILI9882
MIPI-DSI panel profile. The default command sequence is the vendor table from
`doc/HD0549S001/tddi_v3-20250415`; a board can replace it with another static
`Ili9882InitSequence`. `setPanelState()` supports `working`, `sleeping`, and
`low_power` (DCS idle mode) states.

`Ili9882Touch` implements the Ilitek 0x41 I2C protocol, including chip-ID
verification through ICE mode, firmware/panel information, low- and
high-resolution demo reports, and checksum validation. Its `setState()` maps
to the vendor sense/sleep commands: normal sleep uses `SLEEP_IN`, while
`low_power` uses `DEEP_SLEEP_IN`; returning to `working` sends `SLEEP_OUT` and
re-enables sensing.

Initialization tolerates failed ICE chip-ID queries, as some production
firmware rejects debug commands. Normal protocol and firmware queries must
succeed. An explicitly requested software reset still requires ICE support;
the BSP uses hardware reset with `perform_software_reset = false` by default.
Panel/report-format queries omit the F6 preamble. Core-version fallback and
version-dependent response lengths support older firmware. Short command
delays round up to avoid zero-tick waits at a 100 Hz FreeRTOS tick rate.

## OV2710 camera sensor

`Ov2710` implements the portable SCCB register layer for the OV2710. It uses
16-bit big-endian register addresses with 8-bit values and supports the
Espressif `esp_cam_sensor` 2.3.0 reference modes for 1280x720 and 1920x1080
RAW10 at 25 FPS. Both modes require an externally supplied 24 MHz MCLK and a
one-lane 800 Mbps MIPI CSI receiver.

```cpp
#include <pdl/drivers/camera/ov2710/ov2710.hpp>
#include <pdl/ports/esp_idf/i2c_device.hpp>
#include <pdl/ports/esp_idf/task_delay.hpp>

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::camera::Ov2710::defaultI2cAddress,
    pdl::camera::Ov2710::defaultI2cFrequencyHz);
pdl::esp_idf::TaskDelay delay;
pdl::camera::Ov2710 camera(transport, delay);

pdl::camera::Ov2710Config config{};
config.mode = pdl::camera::Ov2710Mode::raw10_1920x1080_25fps;
config.auto_exposure_target = 0x30;

status = camera.initialize(config);
if (pdl::isOk(status))
    status = camera.startStreaming();

// Configure and start the platform CSI/ISP receiver around the sensor stream.

if (camera.isStreaming())
    status = camera.stopStreaming();
status = camera.deinitialize();
```

The driver also exposes product-ID reads, software reset, test pattern,
horizontal mirror, vertical flip, auto-exposure target, and sensor statistics.
It does not own camera power rails, PWDN/reset GPIOs, MCLK, MIPI PHY, CSI/ISP,
V4L2 devices, or frame buffers. Those are BSP and platform responsibilities;
power the sensor and provide MCLK before calling `initialize()`.

## SGM38121 power sequencer

`Sgm38121` owns the portable register protocol for four programmable rails.
The I2C bus must already be initialized; the chip driver registers and removes
its own `I2cDevice`. Keep the bus, transport, and chip objects alive in that
order:

```cpp
#include <pdl/drivers/power/sgm38121/sgm38121.hpp>
#include <pdl/ports/esp_idf/i2c_bus.hpp>
#include <pdl/ports/esp_idf/i2c_device.hpp>

pdl::esp_idf::I2cBus bus;
status = bus.initialize(GPIO_NUM_7, GPIO_NUM_8);

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::power::Sgm38121::defaultI2cAddress,
    pdl::power::Sgm38121::defaultI2cFrequencyHz);
pdl::power::Sgm38121 power(transport);
status = power.initialize();

// Example board policy for an OV2710; keep these choices outside the driver.
if (pdl::isOk(status))
    status = power.setOutputVoltageMv(
        pdl::power::Sgm38121Channel::dvdd1, 1500);
if (pdl::isOk(status))
    status = power.setOutputVoltageMv(
        pdl::power::Sgm38121Channel::avdd1, 2800);
if (pdl::isOk(status))
    status = power.setOutputVoltageMv(
        pdl::power::Sgm38121Channel::avdd2, 3300);
if (pdl::isOk(status))
    status = power.setSequenceSlot(
        pdl::power::Sgm38121Channel::dvdd1,
        pdl::power::Sgm38121SequenceSlot::slot_1);
if (pdl::isOk(status))
    status = power.setSequenceSlot(
        pdl::power::Sgm38121Channel::avdd1,
        pdl::power::Sgm38121SequenceSlot::slot_2);
if (pdl::isOk(status))
    status = power.setSequenceSlot(
        pdl::power::Sgm38121Channel::avdd2,
        pdl::power::Sgm38121SequenceSlot::slot_3);
if (pdl::isOk(status))
    status = power.powerUpSequence();

// Stop the powered peripheral before shutting its rails down.
if (power.isInitialized()) {
    status = power.shutdownSequence();
    if (pdl::isOk(status))
        status = power.deinitialize();
}
status = bus.deinitialize();
```

DVDD accepts 528..1504 mV and AVDD accepts 1504..3424 mV. Requested
voltages are rounded down to the nearest 8 mV register step, so a 1500 mV
DVDD request produces 1496 mV. `initialize()` only verifies communication by
reading the revision register; it does not configure or enable rails.
`deinitialize()` similarly leaves rail state unchanged. The BSP or application
must own the sensor-specific voltages, sequence, reset, clock, and shutdown
policy.

## DRV2605 haptic motor driver

`Drv2605` directly implements the DRV2604/DRV2605 register protocol and has no
dependency on SensorLib or another haptic-driver package. Create the transport
at address `0x5A`, then configure the actuator and waveform library:

```cpp
#include <pdl/drivers/motor/drv2605/drv2605.hpp>

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::motor::Drv2605::defaultI2cAddress,
    pdl::motor::Drv2605::defaultI2cFrequencyHz);
pdl::motor::Drv2605 motor(transport);

pdl::motor::Drv2605Config config{};
config.actuator = pdl::motor::Drv2605Actuator::erm;
config.waveform_library = 1;
config.rated_voltage_register =
    pdl::motor::drv2605ErmRatedVoltageRegister(3000);
config.overdrive_clamp_register =
    pdl::motor::drv2605ErmOverdriveClampRegister(3300);

status = motor.initialize(config);
status = motor.playEffect(1);
```

The driver supports the eight-slot waveform sequencer, RTP amplitude control,
standby, ERM/LRA selection, open-loop configuration, playback status, and
auto-calibration results. Check the actuator data sheet before setting rated
and clamp voltages.

The optional DRV2605 EN pin is board wiring, so it is intentionally not owned
by the generic driver. The BSP or application must drive EN high and wait at
least 1 ms before `initialize()`, then drive it low after `deinitialize()` if
power-down is required.

## QMI8658C inertial measurement unit

`Qmi8658c` implements the portable I2C register protocol for the accelerometer,
gyroscope, and temperature sensor. The transport address is selected by the
board wiring: `0x6A` for SA0 low and `0x6B` for SA0 high. The driver validates
WHO_AM_I (`0x05`), performs the documented reset handshake, configures the
measurement ranges and output data rates, and converts one 14-byte snapshot to
g, degrees per second, and degrees Celsius.

```cpp
#include <pdl/drivers/sensor/qmi8658c/qmi8658c.hpp>
#include <pdl/ports/esp_idf/i2c_device.hpp>
#include <pdl/ports/esp_idf/task_delay.hpp>

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::sensor::Qmi8658c::defaultI2cAddress,
    pdl::sensor::Qmi8658c::defaultI2cFrequencyHz);
pdl::esp_idf::TaskDelay delay;
pdl::sensor::Qmi8658c imu(transport, delay);

pdl::sensor::Qmi8658cConfig config{};
config.mode = pdl::sensor::Qmi8658cMode::accelerometer_and_gyroscope;
config.accelerometer_range = pdl::sensor::Qmi8658cAccelerometerRange::g_4;
config.accelerometer_odr = pdl::sensor::Qmi8658cAccelerometerOdr::hz_125;
config.gyroscope_range = pdl::sensor::Qmi8658cGyroscopeRange::dps_512;
config.gyroscope_odr = pdl::sensor::Qmi8658cGyroscopeOdr::hz_125;
status = imu.initialize(config);

pdl::sensor::Qmi8658cDataReady ready{};
if (pdl::isOk(status))
    status = imu.readDataReady(ready);
if (pdl::isOk(status) && (ready.accelerometer || ready.gyroscope)) {
    pdl::sensor::Qmi8658cMeasurement sample{};
    status = imu.readMeasurement(sample);
    if (pdl::isOk(status)) {
        // Use sample.acceleration_g, sample.angular_rate_dps, and
        // sample.temperature_c here.
    }
}

if (imu.isInitialized())
    status = imu.deinitialize();
```

The generic driver exposes the chip's data-ready status bits but does not own
the board INT pin, ISR, task notification, axis remapping, bias calibration, or
orientation fusion. Those remain BSP/application responsibilities. The port is
based on the QMI8658C rev. 0.9 data sheet and the existing ESP-IDF reference
driver supplied with this project.

## QMC6309 magnetometer

`Qmc6309` implements the portable register protocol and returns raw signed
samples plus magnetic field values in gauss. The `0x7C` transport address is
already a 7-bit I2C address and must not be shifted. Board wiring, magnetic
calibration, declination, and heading calculation remain application concerns.

```cpp
#include <pdl/drivers/sensor/qmc6309/qmc6309.hpp>
#include <pdl/ports/esp_idf/i2c_device.hpp>
#include <pdl/ports/esp_idf/task_delay.hpp>

pdl::esp_idf::I2cDevice transport(
    bus,
    pdl::sensor::Qmc6309::defaultI2cAddress,
    pdl::sensor::Qmc6309::defaultI2cFrequencyHz);
pdl::esp_idf::TaskDelay delay;
pdl::sensor::Qmc6309 magnetometer(transport, delay);

pdl::sensor::Qmc6309Config config{};
config.mode = pdl::sensor::Qmc6309OperationMode::continuous_measurement;
config.range = pdl::sensor::Qmc6309Range::gauss_8;
config.output_data_rate = pdl::sensor::Qmc6309OutputDataRate::hz_50;
config.oversampling = pdl::sensor::Qmc6309Oversampling::x8;
status = magnetometer.initialize(config);

bool ready{};
if (pdl::isOk(status))
    status = magnetometer.isDataReady(ready);
if (pdl::isOk(status) && ready) {
    pdl::sensor::Qmc6309Measurement measurement{};
    status = magnetometer.readMeasurement(measurement);
    if (pdl::isOk(status)) {
        // Use measurement.x_gauss, y_gauss, and z_gauss here.
    }
}

if (magnetometer.isInitialized())
    status = magnetometer.deinitialize();
```

Reading the status register can consume the device's data-ready indication, so
the driver latches data-ready and overflow flags until the corresponding
six-byte measurement has been read successfully. `readMeasurement()` returns
`Status::busy` without changing its output when no sample is ready. Self-test
values outside the documented `-50..-1` range are returned with
`Status::invalid_data`.

## ESP-IDF SPI bus

`SpiBus` owns one ESP-IDF general-purpose SPI host. `SpiDevice` registers one
chip-select device on that bus and implements the platform-neutral
`pdl::SpiDevice` interface:

```cpp
#include <pdl/ports/esp_idf/spi_bus.hpp>
#include <pdl/ports/esp_idf/spi_device.hpp>

pdl::esp_idf::SpiBus spi_bus;
status = spi_bus.initialize(GPIO_NUM_12, GPIO_NUM_13, GPIO_NUM_11);

pdl::esp_idf::SpiDevice::Config config{};
config.chip_select = GPIO_NUM_10;
config.frequency_hz = 10'000'000;
config.mode = 0;
config.half_duplex = true;

pdl::esp_idf::SpiDevice spi_device(spi_bus, config);
status = spi_device.initialize();

const std::uint8_t command[]{0x80};
std::uint8_t response[2]{};
status = spi_device.writeRead(
    command, sizeof(command), response, sizeof(response), 100);
```

Construct and initialize objects in this order: `SpiBus`, `SpiDevice`, chip
driver. Destroy or deinitialize them in reverse order. `transfer()` performs
simultaneous full-duplex exchange and requires `half_duplex = false`.
`writeRead()` performs a half-duplex write phase followed by a read phase with
CS held active and requires `half_duplex = true`. A transaction timeout limits
waiting for the local device lock and ESP-IDF queue space; once queued, the
call waits for hardware completion so caller-owned buffers remain valid.
