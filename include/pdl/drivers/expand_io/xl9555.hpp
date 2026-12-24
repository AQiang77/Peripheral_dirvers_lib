#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::expand_io
{
enum class Xl9555PinMode : std::uint8_t
{
    output = 0,
    input = 1,
};

class Xl9555
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x22;
    static constexpr std::uint8_t pinCount = 16;
    static constexpr std::uint16_t allPins = 0xFFFF;

    explicit Xl9555(I2cDevice &device) noexcept;

    [[nodiscard]] Status initialize();
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    // Pin 0..7 maps to P0_0..P0_7; pin 8..15 maps to P1_0..P1_7.
    [[nodiscard]] Status setPinMode(
        std::uint8_t pin,
        Xl9555PinMode mode,
        std::uint32_t timeout_ms = 100);
    // Bits set to 1 are inputs; bits cleared to 0 are outputs.
    [[nodiscard]] Status setPinModes(
        std::uint16_t input_mask,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setAllPinModes(
        Xl9555PinMode mode,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] std::uint16_t inputMask() const noexcept;

    [[nodiscard]] Status readPin(
        std::uint8_t pin,
        bool &high,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readInputs(
        std::uint16_t &levels,
        std::uint32_t timeout_ms = 100);

    // Output latches may be preloaded while a pin is configured as an input.
    [[nodiscard]] Status writePin(
        std::uint8_t pin,
        bool high,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status writeOutputs(
        std::uint16_t levels,
        std::uint32_t timeout_ms = 100);
    // Changes every currently configured output without altering input latches.
    [[nodiscard]] Status writeAllOutputs(
        bool high,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] std::uint16_t outputLatches() const noexcept;

    [[nodiscard]] Status setPinPolarityInverted(
        std::uint8_t pin,
        bool inverted,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setPolarityInversion(
        std::uint16_t inverted_mask,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] std::uint16_t polarityInversionMask() const noexcept;

    // XL9555 has no hardware interrupt mask. This mask filters changed pins in
    // software; the physical INT pin can still assert for any input change.
    [[nodiscard]] Status configureInterrupts(
        std::uint16_t input_pin_mask,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] std::uint16_t interruptMask() const noexcept;
    // Reading both input ports clears the XL9555 INT condition. Outputs remain
    // unchanged on failure.
    [[nodiscard]] Status readInterruptStatus(
        std::uint16_t &changed_pins,
        std::uint16_t &levels,
        std::uint32_t timeout_ms = 100);

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegisterPair(
        std::uint8_t first_register,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegisterPair(
        std::uint8_t first_register,
        std::uint16_t value,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    std::uint16_t input_mask_{allPins};
    std::uint16_t output_latches_{allPins};
    std::uint16_t polarity_inversion_mask_{};
    std::uint16_t interrupt_mask_{};
    std::uint16_t last_input_levels_{};
    bool initialized_{false};
};
}
