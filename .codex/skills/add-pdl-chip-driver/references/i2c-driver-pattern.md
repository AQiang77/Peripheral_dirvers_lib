# I2C Driver Pattern

## Contents

- Construction and lifecycle
- Register helpers
- Read and write semantics
- Mock transport contract
- Common failure cases

## Construction And Lifecycle

Use the injected `pdl::I2cDevice`; the chip class does not know pins, bus
ports, or ESP-IDF handles:

```cpp
class Abc123
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x00;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;

    explicit Abc123(I2cDevice &device) noexcept : device_(device) {}

    [[nodiscard]] Status initialize();
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

private:
    I2cDevice &device_;
    bool initialized_{};
};
```

The application constructs objects in lifetime order:

```cpp
pdl::esp_idf::I2cBus bus;
status = bus.initialize(sda, scl);

pdl::esp_idf::I2cDevice transport(
    bus, Abc123::defaultI2cAddress, Abc123::defaultI2cFrequencyHz);
Abc123 chip(transport);
status = chip.initialize();
```

Construct the transport only after the current `I2cBus` is initialized because
the ESP-IDF adapter captures its native handle during construction.

## Register Helpers

Keep helpers private and adapt address width and byte order to the data sheet.
For a one-byte register address:

```cpp
Status Abc123::readRegister(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t result{};
    const Status status = device_.writeRead(
        &address, sizeof(address), &result, sizeof(result), timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Abc123::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Abc123::updateRegisterBits(
    std::uint8_t address,
    std::uint8_t mask,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t previous{};
    Status status = readRegister(address, previous, timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t updated = static_cast<std::uint8_t>(
        (previous & static_cast<std::uint8_t>(~mask)) | (value & mask));
    return updated == previous
               ? Status::ok
               : writeRegister(address, updated, timeout_ms);
}
```

Do not use `updateRegisterBits()` for W1C, W0C, write-only, command, FIFO, or
self-clearing registers. Write their documented command value directly.

For multi-byte registers, read into a byte array and combine with explicit
casts. Confirm endianness independently for register addresses and payloads.

## Read And Write Semantics

- Use `writeRead()` when the chip requires a repeated start between the
  register address and response.
- Use one burst only if the data sheet guarantees contiguous autoincrement.
- Do not split an atomic register pair or snapshot unless the chip documents
  stable latching behavior.
- Preserve output parameters on all errors:

```cpp
std::uint16_t value{};
const Status status = readRaw(value, timeout_ms);
if (isError(status))
    return status;
if (value > kMaximum)
    return Status::invalid_data;
output = value;
return Status::ok;
```

- Reject invalid ranges before bus traffic.
- Name physical-unit APIs and document quantization. Decide and test whether
  encoding rounds down, rounds up, or rejects nonrepresentable values.
- Use fixed-width integer arithmetic wide enough to avoid intermediate
  overflow. Treat signed sensor/current fields explicitly.

## Mock Transport Contract

Create a test double implementing all `I2cDevice` virtual functions. Track:

```text
initialize/deinitialize call counts and injected statuses
write/writeRead call counts and injected statuses
last timeout and transmitted bytes
register array or queued responses
ordered transaction history for multi-step commands
```

Use a register array for ordinary devices and a queued transaction script when
reads have side effects, banks/windows, FIFO semantics, or repeated addresses.

Test at least:

1. Correct identity accepts initialization.
2. Wrong identity returns `device_not_found` and cleans up transport.
3. Every post-transport initialization failure cleans up.
4. Read failure leaves output unchanged.
5. Read-modify-write preserves unrelated bits and avoids redundant writes.
6. Boundary physical values encode to independently calculated bytes.
7. Invalid arguments cause zero bus traffic.
8. Burst and repeated-start operations have exact byte order and length.
9. W1C/interrupt clear operations write only the intended bits.

## Common Failure Cases

- Constructing ESP-IDF `I2cDevice` before `I2cBus::initialize()` captures a
  null native handle.
- Setting `initialized_` too late prevents initialization from calling public
  helpers that enforce ready state; setting it too early without rollback
  leaves a half-initialized object.
- Returning partially decoded structs after a later transfer fails leaks mixed
  old/new state.
- A generic read-modify-write on volatile status or W1C fields clears events.
- Copying Arduino delays or Wire calls into the chip driver destroys platform
  portability.
- Using host-endian casts or packed structs for wire payloads creates alignment
  and endianness bugs.
