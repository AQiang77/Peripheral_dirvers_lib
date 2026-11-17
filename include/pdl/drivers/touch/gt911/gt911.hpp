#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::touch
{
struct Gt911TouchPoint
{
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint16_t strength{};
    std::uint8_t track_id{};
};

struct Gt911TouchData
{
    static constexpr std::size_t maximumPoints = 5;
    std::uint8_t finger_count{};
    std::array<Gt911TouchPoint, maximumPoints> points{};
};

class Gt911Touch
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x5D;
    static constexpr std::uint16_t alternateI2cAddress = 0x14;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 100000;

    // BSP owns reset/INT address selection and startup delays. Transport must
    // outlive the chip. Call deinitialize() before destroying the transport.
    explicit Gt911Touch(I2cDevice &device) noexcept;
    Gt911Touch(const Gt911Touch &) = delete;
    Gt911Touch &operator=(const Gt911Touch &) = delete;

    [[nodiscard]] Status initialize(std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;
    [[nodiscard]] Status readProductId(
        std::array<std::uint8_t, 3> &id,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readConfigVersion(
        std::uint8_t &version,
        std::uint32_t timeout_ms = 100) const;

    // busy means no fresh report; keep the previous input state. A successful
    // zero-contact report means release. Ready reports are acknowledged by
    // writing 0 to 0x814E, after reading all points. Outputs stay unchanged on
    // errors, including a failed acknowledgement. Coordinates/strength are
    // raw little-endian controller values, without BSP orientation/scaling.
    [[nodiscard]] Status readTouchData(
        Gt911TouchData &data,
        std::uint32_t timeout_ms = 100) const;

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegister(
        std::uint16_t address, std::uint8_t *data, std::size_t size,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegisterByte(
        std::uint16_t address, std::uint8_t value,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    bool initialized_{};
};
}
