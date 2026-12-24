#pragma once

#include <cstdint>

#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::led
{
struct Aw21009Config
{
    std::uint8_t channel_count{9}; // Use LED1 through LEDn, 1..9.
    std::uint8_t global_current{}; // GCC code 0..255. Zero keeps all outputs off.
};

class Aw21009
{
public:
    // AD1/AD0 select 0x20, 0x21, 0x24 or 0x25. The reference board uses 0x25.
    static constexpr std::uint16_t defaultI2cAddress = 0x25;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint8_t maxChannels = 9;
    static constexpr std::uint16_t maxBrightness = 4095;

    // The BSP supplies power and asserts EN at least 2 ms before initialize().
    // Both dependencies must outlive the driver. Serialize access externally.
    Aw21009(I2cDevice &device, Delay &delay) noexcept : device_(device), delay_(delay) {}
    Aw21009(const Aw21009 &) = delete;
    Aw21009 &operator=(const Aw21009 &) = delete;

    // Software reset clears all nine outputs. Selected channels start with
    // full current scale and zero PWM. Timeouts apply per I2C transaction.
    [[nodiscard]] Status initialize(
        const Aw21009Config &config = {}, std::uint32_t timeout_ms = 100);
    // Releases the transport only. Set all brightness to zero first to blank.
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

    // Channels are 1-based. Brightness is a 12-bit PWM code (0..4095).
    // Each call latches once. Retry a failed write before another update,
    // since incomplete writes can leave pending values in the chip.
    [[nodiscard]] Status setLedBrightness(
        std::uint8_t led, std::uint16_t brightness, std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setAllBrightness(
        std::uint16_t brightness, std::uint32_t timeout_ms = 100);

    // Raw GCC and SL codes, 0..255. Choose a safe current for the board's
    // REXT, LEDs and supply before increasing the PWM duty cycle.
    [[nodiscard]] Status setGlobalCurrent(
        std::uint8_t code, std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setChannelScale(
        std::uint8_t led, std::uint8_t code, std::uint32_t timeout_ms = 100);

private:
    [[nodiscard]] Status configure(const Aw21009Config &config, std::uint32_t timeout_ms);
    [[nodiscard]] Status readRegister(
        std::uint8_t address, std::uint8_t &value, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegister(
        std::uint8_t address, std::uint8_t value, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status updateBits(
        std::uint8_t address, std::uint8_t mask, std::uint8_t value, std::uint32_t timeout_ms);
    [[nodiscard]] Status writeBrightness(
        std::uint8_t first, std::uint8_t count, std::uint16_t brightness, std::uint32_t timeout_ms);

    I2cDevice &device_;
    Delay &delay_;
    std::uint8_t channel_count_{};
    bool initialized_{};
};
}
