#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::keypad_scan
{
struct Tca8418Config
{
    // Bit n selects ROWn or COLn. Select at least one row and one column.
    std::uint8_t row_mask{};      // ROW0..7
    std::uint16_t column_mask{};  // COL0..9
    bool key_interrupt_enabled{true};
};

struct Tca8418KeyEvent
{
    std::uint8_t code{};   // 1..80 = row * 10 + column + 1
    std::uint8_t row{};    // Physical ROW0..7
    std::uint8_t column{}; // Physical COL0..9
    bool pressed{};        // false on release
};

struct Tca8418KeyEvents
{
    static constexpr std::size_t capacity = 10;
    std::array<Tca8418KeyEvent, capacity> events{};
    std::uint8_t count{};
};

class Tca8418
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x34;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;

    // Use an isolated bus if another device responds at 0x34. There is no
    // chip ID register. The transport must outlive the driver.
    // The BSP handles power, active-low INT and RESET (at least 120 us low
    // and 120 us recovery).
    explicit Tca8418(I2cDevice &device) noexcept : device_(device) {}
    Tca8418(const Tca8418 &) = delete;
    Tca8418 &operator=(const Tca8418 &) = delete;

    // Configure the matrix and discard pending FIFO entries. All timeouts
    // are per I2C transfer. Deinitialization releases only the transport.
    [[nodiscard]] Status initialize(
        const Tca8418Config &config, std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

    // Poll or call from an IRQ worker until count is zero. A batch consumes
    // up to ten FIFO entries, skipping GPI events. On error the output stays
    // unchanged, but entries already popped from hardware cannot be restored.
    [[nodiscard]] Status readKeyEvents(
        Tca8418KeyEvents &events, std::uint32_t timeout_ms = 100) const;

    // Restrict scanning to a subset of the configured columns (zero disables
    // all columns). Every row in a retained column remains active. This is
    // independent of the chip's timed two-key unlock sequence.
    [[nodiscard]] Status lockKeypad(
        std::uint16_t keep_columns, std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status unlockKeypad(std::uint32_t timeout_ms = 100);

private:
    using FifoBytes = std::array<std::uint8_t, Tca8418KeyEvents::capacity>;

    [[nodiscard]] Status readRegister(
        std::uint8_t address, std::uint8_t &value, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegister(
        std::uint8_t address, std::uint8_t value, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureBits(
        std::uint8_t address, std::uint8_t mask, std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureColumns(
        std::uint16_t columns, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readEventCount(
        std::uint8_t &count, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status popEvents(
        FifoBytes &bytes, std::uint8_t count, std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    std::uint16_t column_mask_{};
    bool initialized_{};
};
}
