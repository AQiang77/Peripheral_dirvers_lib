# PDL Library Architecture

## Contents

- Component map
- Dependency boundaries
- API and lifecycle conventions
- Status and logging conventions
- Existing exemplars
- File placement

## Component Map

Treat the directory containing this Skill as the library root only after
confirming these live paths:

```text
include/pdl/core/                 Status and logging API
include/pdl/interfaces/           Platform-neutral transport interfaces
include/pdl/drivers/              Public chip APIs
src/core/                         Shared implementations
src/drivers/                      Chip protocol implementations
port/esp_idf/include/pdl/ports/   ESP-IDF adapter APIs
port/esp_idf/src/                 ESP-IDF adapter implementations
CMakeLists.txt                    ESP-IDF component sources/dependencies
Kconfig                           Component-wide compile-time options
```

Modern chip paths use one directory per chip:

```text
include/pdl/drivers/<category>/<chip>/<chip>.hpp
src/drivers/<category>/<chip>/<chip>.cpp
src/drivers/<category>/<chip>/<chip>_registers.hpp
```

Do not copy older flat-path exceptions when adding a new chip.

## Dependency Boundaries

The preferred dependency direction is:

```text
chip -> pdl interface <- platform adapter -> native SDK
  ^
  |
BSP/application owns board wiring and policy
```

For I2C, `pdl::I2cDevice` owns the portable contract. The ESP-IDF
`pdl::esp_idf::I2cDevice` translates it to `i2c_master_*` calls. Keep ESP-IDF
handles, GPIO types, FreeRTOS delays, and `esp_err_t` out of a portable public
chip header.

If a native SDK extension is the actual API contract, such as an ESP-IDF LCD
panel wrapper, platform coupling may be necessary. Isolate it and do not use
that exception as the default pattern for register-based devices.

The BSP/application owns:

- SDA/SCL pins, bus port, pull-ups, chip-select, and bus frequency policy;
- reset, enable, power, IRQ/INT/ALERT/DRDY pins and ISR-to-task signaling;
- battery-safe charge policy, panel command tables, calibration data, and
  product defaults;
- object lifetime in the order bus, device transport, chip driver.

The generic driver owns:

- chip register protocol and identity validation;
- field encoding/decoding, units, ranges, and error handling;
- device-local state and protocol-defined reset/configuration;
- semantic operations such as `readTouchData()` or `playEffect()`.

## API And Lifecycle Conventions

- Inject dependencies by reference and delete copying when ownership could be
  ambiguous.
- Use `initialize()`, `deinitialize()`, `isInitialized()`, and a private
  `initialized_` flag for stateful drivers.
- Return `Status::already_initialized` and `Status::not_initialized`
  consistently.
- Validate a nonzero timeout before transport calls.
- Use lower camelCase methods and unit suffixes: `readVoltageMv`,
  `setCurrentMa`, `timeout_ms`.
- Model closed value sets with `enum class`; model related snapshots with
  structs initialized to safe defaults.
- Leave output references unchanged on failure by decoding into locals first.
- Avoid a public raw register API unless it is a deliberate extension point.
- Keep register tables private to the implementation.

Initialization usually follows:

```text
reject duplicate init
initialize transport
mark state only when helper preconditions require it
read and validate identity/capabilities
apply protocol-level initialization
on failure: deinitialize transport and clear state
on success: log identity and return ok
```

Do not automatically apply board-specific power limits or calibration data.

## Status And Logging Conventions

Use the existing `pdl::Status` vocabulary:

| Condition | Status |
| --- | --- |
| Success | `ok` |
| Bad argument/range/timeout | `invalid_argument` |
| API used before initialization | `not_initialized` |
| Duplicate initialization | `already_initialized` |
| Identity mismatch or absent device | `device_not_found` |
| Transfer deadline | `timeout` |
| Bus/native SDK failure | `io_error` or translated specific status |
| Valid transfer, impossible payload | `invalid_data` |
| Unsupported chip feature/value | `unsupported` |

Use logs by intent:

- `PDL_LOGE`: transport failure, identity mismatch, failed cleanup;
- `PDL_LOGW`: repeated lifecycle call, recoverable state, dangerous action;
- `PDL_LOGI`: successful initialization/deinitialization and major mode change;
- `PDL_LOGD`: decoded values or useful protocol detail.

The log macros already add level, file, and line. Do not add manual prefixes.
Cast narrow integer arguments to the type required by printf format strings.

## Existing Exemplars

Inspect live files rather than relying on this list alone:

- `Axp517`: broad typed API, units, status/fault decoding, IRQ and ADC logic.
- `Drv2605`: identity variants, configuration struct, read-modify-write,
  sequence operations, and transactional initialization.
- `JadardTouch`: multi-byte register addresses and parsed report structures.
- `Xl9555`: cached register state and software-filtered interrupt changes; its
  flat public header path is legacy structure.
- `Jd9365`: platform-native ESP-IDF panel wrapper; use only as an example for
  framework-extension drivers, not portable register drivers.
- `I2cBus`, `I2cDevice`, `SpiBus`, `SpiDevice`, and `GpioInterrupt` under
  `port/esp_idf`: platform adapters and native error translation.

Select the exemplar matching the protocol challenge, not merely the same
device category.

## File Placement

For a new I2C chip named `Abc123` in category `sensor`:

```text
include/pdl/drivers/sensor/abc123/abc123.hpp
src/drivers/sensor/abc123/abc123.cpp
src/drivers/sensor/abc123/abc123_registers.hpp
```

Add `src/drivers/sensor/abc123/abc123.cpp` to component `SRCS`. A private
register header does not belong in public include paths.

For a new bus type, add a minimal interface under `include/pdl/interfaces/`
and its ESP-IDF adapter under `port/esp_idf/`. Do not add native SDK types to
the portable interface. Reuse `pdl::SpiDevice` for ordinary full-duplex or
half-duplex SPI register protocols.
