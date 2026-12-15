---
name: add-pdl-chip-driver
description: Add and port MCU peripheral chip drivers into this repository's peripheral_drivers_lib. Use when implementing a new charger, PMIC, sensor, touch controller, display controller, motor or haptic driver, camera companion, GPIO expander, button or input device, bus abstraction, or platform adapter; when migrating vendor Arduino, C, or ESP-IDF code into PDL; or when extending an existing PDL chip with registers, APIs, logging, tests, CMake/Kconfig, and ESP-IDF integration.
---

# Add PDL Chip Driver

Build a verified, portable chip driver that follows the library's ownership,
status, logging, and test conventions.

## Load The Right References

1. Read [references/library-architecture.md](references/library-architecture.md)
   before designing or editing a driver.
2. For an I2C chip, also read
   [references/i2c-driver-pattern.md](references/i2c-driver-pattern.md).
3. Before finishing, read
   [references/validation-checklist.md](references/validation-checklist.md).

## Locate And Inspect The Library

1. Locate the component root by finding `include/pdl/core/status.hpp`,
   `src/drivers`, and `port/esp_idf`. Call it `PDL_ROOT`.
2. Read `PDL_ROOT/CMakeLists.txt`, `Kconfig`, the relevant transport interface,
   and the closest existing driver. Do not assume paths or test harnesses from
   an older checkout.
3. Inspect the worktree before editing. Preserve unrelated user changes.
4. Search the workspace for vendor code, BSP setup, examples, and tests for the
   same chip. Treat them as evidence, not automatically as good architecture.

## Establish Evidence Before Coding

Collect the chip data sheet revision, errata, known-good reference code, board
schematic facts, and expected identity values. Confirm at least:

- bus type, address or chip-select behavior, maximum bus speed, and mode;
- register address width, byte order, burst/autoincrement behavior, and
  repeated-start requirements;
- reset, startup, and operation timing;
- ID/version registers and supported variants;
- reserved bits, read-only bits, volatile bits, W1C/W0C/self-clearing fields;
- conversion formulas, valid ranges, steps, units, sentinel values, and signed
  encodings;
- interrupt polarity, clearing behavior, and whether the MCU IRQ pin is board
  wiring rather than chip protocol.

Never infer masks, ranges, or conversion formulas from register names. If a
field cannot be verified, omit that high-level operation, preserve it as a raw
documented limitation, or request the missing source. Do not silently guess.

## Choose The Ownership Boundary

Keep these responsibilities separate:

```text
application/BSP        pins, reset/power GPIO, IRQ task, board defaults
chip driver            register protocol, validation, decoding, state
transport interface    platform-neutral bus operations
port/<platform>        native SDK handles and error translation
```

- Inject the transport into the chip object. Do not let a portable chip driver
  create an ESP-IDF bus or own board SDA/SCL pins.
- Preserve lifetime order: bus outlives transport; transport outlives chip.
- Keep reset, enable, interrupt, alert, and data-ready GPIO ownership in the
  BSP unless the library already has an appropriate injected interface.
- If the chip requires a capability the library lacks, add the smallest useful
  platform-neutral interface and implement it under `port/esp_idf`.
- Do not call ESP-IDF or FreeRTOS directly from a new portable driver. A wrapper
  whose public contract is itself an ESP-IDF framework object is an explicit
  exception and should be isolated as platform-specific code.

## Design The Public API

1. Put the public header under
   `include/pdl/drivers/<category>/<chip>/<chip>.hpp`.
2. Use the matching `pdl::<category>` namespace and PascalCase class name.
3. Expose user operations, typed states, and configuration structures. Keep
   raw register access private unless a documented extension use case requires
   it.
4. Encode units in names such as `setCurrentMa`, `readVoltageMv`, and
   `timeout_ms`. Document exact ranges, steps, rounding, and dangerous actions.
5. Return `pdl::Status`; mark actionable results `[[nodiscard]]`. Avoid
   exceptions and hidden heap allocation in normal register operations.
6. Use output references only when the output remains unchanged on failure.
   Decode into a local value and commit it after all reads and validation pass.
7. Give operations a bounded timeout, normally defaulting to 100 ms. Reject a
   zero timeout consistently.
8. Provide `initialize()`, `deinitialize()`, and `isInitialized()` when the
   object owns transport registration or maintains runtime state.

## Implement The Driver

1. Put implementation in `src/drivers/<category>/<chip>/<chip>.cpp`.
2. Put private register addresses and fields in a nearby
   `<chip>_registers.hpp`. Prefer scoped `inline constexpr` values over public
   preprocessor macros.
3. Centralize register reads, writes, burst operations, and read-modify-write
   helpers. Use the transport's `writeRead()` for repeated-start transactions.
4. Preserve reserved bits with read-modify-write. Handle W1C and self-clearing
   fields explicitly rather than through a generic helper.
5. Validate state and arguments before bus traffic. Return `invalid_data` for
   successful transfers containing impossible or unsupported values.
6. Make initialization transactional: initialize the transport, validate chip
   identity, apply only documented non-board-specific setup, and deinitialize
   on every later failure. Set `initialized_` at the point required by helper
   calls, then roll it back on failure.
7. Make deinitialization idempotence explicit through
   `not_initialized`; clear state only after successful transport cleanup.
8. Add `PDL_LOGE/W/I/D` at meaningful boundaries. Do not log every register in
   the chip layer when the transport already logs transactions. Never print
   secrets, large payloads, or misleading success messages.
9. Keep board-specific default voltages, currents, timings, panel sequences,
   calibration blobs, and battery parameters outside the generic driver.

## Integrate The Build

1. Add every new `.cpp` to `PDL_ROOT/CMakeLists.txt`.
2. Add SDK dependencies only for port code or an explicitly platform-specific
   wrapper. A normal chip driver should compile against PDL interfaces.
3. Add Kconfig options only for compile-time library behavior. Do not put board
   wiring or product power policy in the library Kconfig.
4. For every new chip driver or supported variant, update both
   `PDL_ROOT/readme.md` (English) and `PDL_ROOT/readme_cn.md` (Simplified Chinese)
   in the same change. Keep the two tables in sync. Include the category,
   chip or family, interface, capabilities, and public header link. Update the
   MCU support table when targets or hardware requirements change. Distinguish
   confirmed targets from potential ports. Keep both root READMEs free of usage
   examples.

## Test From Transactions Upward

Find the current unit-test component. If none exists in this checkout, report
that clearly and add a test harness only when its ownership and build pattern
are established.

Use a mock transport to verify:

- exact transmitted bytes, register addresses, byte order, and burst lengths;
- initialization identity checks and cleanup after each failure point;
- before-init, double-init, double-deinit, timeout, null/empty, and boundary
  behavior;
- reserved-bit preservation, W1C behavior, conversion limits, rounding, signed
  values, and invalid register encodings;
- output values remain unchanged after transport or validation failures;
- status/fault/interrupt decoding and clear sequences;
- all supported chip variants and rejection of unsupported identities.

Derive expected bytes independently from the data sheet. Do not generate test
expectations by calling the production conversion helper under test.

## Verify And Report

Run the checks in `references/validation-checklist.md`. Build at least the
library's real ESP-IDF consumer and the unit-test firmware when present. Run
hardware smoke tests only when a board and permission are available.

In the final report, distinguish among compiled, unit-tested, and hardware-
verified behavior. Name any data-sheet uncertainty, unimplemented advanced
feature, board dependency, or environment warning. Never claim hardware
verification from a successful build alone.
