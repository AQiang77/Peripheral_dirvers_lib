# AW86224

This driver ports the register protocol from the supplied AW86224 RT-Thread
reference implementation into the PDL transport and lifecycle model.

- The device uses 7-bit I²C address `0x58`, one-byte register addresses and
  repeated-start register reads. The reference bus speed is 400 kHz.
- Power enable, hardware reset, interrupt wiring and bus construction remain
  BSP responsibilities. The driver constructor accepts an injected
  `pdl::I2cDevice` and `pdl::Delay`.
- RAM waveform data is supplied through `loadWaveform`. The vendor waveform
  blob is intentionally not embedded because it is product data and the PDL
  skill keeps such data outside a generic chip driver.
- F0, LRA resistance and VBAT conversion formulas follow the supplied
  reference implementation. Their units are tenths of hertz, milliohms and
  millivolts respectively.

The source identifies AW86224 by requiring chip-ID bits `0x40` and `0x01` to
be zero, matching the supplied header. Hardware verification still requires a
board with the AW86224 connected and its power/reset sequence configured by
the BSP.
