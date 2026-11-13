#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::touch
{
struct JadardTouchPoint
{
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint8_t strength{};
};

struct JadardTouchData
{
    static constexpr std::size_t maximumPoints = 5;

    std::uint8_t finger_count{};
    bool edge_touch{};
    std::array<JadardTouchPoint, maximumPoints> points{};
};

class JadardTouch
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x68;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 200000;

    explicit JadardTouch(I2cDevice &device) noexcept;

    [[nodiscard]] Status initialize(bool perform_software_reset = true);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status softReset(std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readChipId(
        std::array<std::uint8_t, 2> &id,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readFirmwareVersion(
        std::array<std::uint8_t, 8> &version,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readResolution(
        std::uint16_t &x_resolution,
        std::uint16_t &y_resolution,
        std::uint32_t timeout_ms = 100) const;
    // A successful read with finger_count == 0 means no active touch.
    [[nodiscard]] Status readTouchData(
        JadardTouchData &data,
        std::uint32_t timeout_ms = 100) const;

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegister(
        std::uint32_t address,
        std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms,
        bool include_window,
        std::uint8_t window) const;
    [[nodiscard]] Status writeRegisterByte(
        std::uint32_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    bool initialized_{};
};
}
