# Driver Validation Checklist

## Source And Protocol

- [ ] Record the data sheet/revision and any reference implementation used.
- [ ] Verify address, bus mode/frequency, register width, and byte order.
- [ ] Verify reset/startup delays and first legal transaction time.
- [ ] Verify identity values and supported silicon variants.
- [ ] Review every touched register for reserved, volatile, W1C/W0C, and
      self-clearing bits.
- [ ] Recalculate unit conversions and boundary encodings independently.

## Architecture

- [ ] Keep generic public headers free of platform SDK types.
- [ ] Inject transport and keep bus/device/chip lifetime order explicit.
- [ ] Keep board pins, IRQ task wiring, and product defaults in BSP/application.
- [ ] Put public API, implementation, and private registers in their expected
      directories.
- [ ] Add source files and only necessary dependencies to CMake.
- [ ] Check that `PDL_ROOT/readme.md` (English) and `PDL_ROOT/readme_cn.md`
      (Simplified Chinese) list the same drivers and variants, link to the
      correct headers and reflect the same MCU and build constraints.
      Keep usage examples out of both root READMEs.
- [ ] Use existing `Status` and log facilities.

## API Behavior

- [ ] Cover initialize, duplicate initialize, deinitialize, and duplicate
      deinitialize behavior.
- [ ] Reject zero timeout and invalid ranges before traffic.
- [ ] Preserve output parameters on failures.
- [ ] Return `invalid_data` for impossible transferred values.
- [ ] Document units, ranges, rounding, side effects, and dangerous actions.
- [ ] Clean up transport and internal state after partial initialization.

## Tests

- [ ] Verify exact write bytes and repeated-start read commands.
- [ ] Test read/write transport errors at meaningful sequence steps.
- [ ] Test lower/upper bounds and one value outside each bound.
- [ ] Test read-modify-write preservation and no-op writes.
- [ ] Test byte order, sign extension, scaling, status/fault decoding, and
      interrupt clearing.
- [ ] Test all identity variants and unsupported identity rejection.
- [ ] Confirm tests calculate expected values independently of production code.

## Commands And Inspection

Run from the relevant repository/workspace and adapt build commands to the
live project:

```powershell
rg --files <pdl-root>
rg -n "<ChipName>|<chip_name>|<register>" <workspace>
git -C <pdl-root> diff --check
git -C <pdl-root> diff --stat
```

Then:

- [ ] Build the component through a real ESP-IDF consumer.
- [ ] Build and run the unit-test target when available.
- [ ] Inspect compiler warnings; do not hide new warnings globally.
- [ ] Confirm disabled log levels compile out without evaluating arguments.
- [ ] If hardware is available, read ID, exercise one read and one reversible
      write, test failure recovery, and observe IRQ behavior.
- [ ] Avoid destructive power, flash, OTP, calibration, ship-mode, or high-
      current tests without explicit authorization and a recovery path.

## Handoff

Report separately:

- files and public APIs added;
- data-sheet assumptions and intentionally omitted features;
- compile targets completed;
- unit tests built and actually executed;
- hardware tests actually performed;
- remaining board integration or safety work.
