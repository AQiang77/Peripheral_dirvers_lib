#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::camera
{
enum class Ov2710Mode : std::uint8_t
{
    raw10_1280x720_25fps,
    raw10_1920x1080_25fps,
};

struct Ov2710ModeInfo
{
    std::uint16_t width{};
    std::uint16_t height{};
    std::uint8_t frames_per_second{};
    std::uint8_t bits_per_pixel{};
    std::uint8_t mipi_lane_count{};
    std::uint32_t input_clock_hz{};
    std::uint32_t mipi_lane_rate_bps{};
};

struct Ov2710Config
{
    Ov2710Mode mode{Ov2710Mode::raw10_1280x720_25fps};
    std::uint8_t auto_exposure_target{0x30};
};

struct Ov2710Statistics
{
    std::uint8_t red_average{};
    std::uint8_t green_average{};
    std::uint8_t blue_average{};
    // Fixed-point analog gain, where 16 represents 1.0x.
    std::uint16_t analog_gain_x16{};
    std::uint32_t exposure_raw{};
};

[[nodiscard]] constexpr Ov2710ModeInfo ov2710ModeInfo(
    Ov2710Mode mode) noexcept
{
    switch (mode)
    {
    case Ov2710Mode::raw10_1280x720_25fps:
        return {1280, 720, 25, 10, 1, 24'000'000, 800'000'000};
    case Ov2710Mode::raw10_1920x1080_25fps:
        return {1920, 1080, 25, 10, 1, 24'000'000, 800'000'000};
    }
    return {};
}

class Ov2710
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x36;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint16_t expectedProductId = 0x2710;
    static constexpr std::uint8_t minimumAutoExposureTarget = 2;
    static constexpr std::uint8_t maximumAutoExposureTarget = 235;

    Ov2710(I2cDevice &device, Delay &delay) noexcept;

    // The BSP must power the sensor and provide a stable 24 MHz MCLK first.
    // Initialization validates PID 0x2710 and leaves the selected mode stopped.
    [[nodiscard]] Status initialize(const Ov2710Config &config = {});
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;
    [[nodiscard]] bool isConfigured() const noexcept;
    [[nodiscard]] bool isStreaming() const noexcept;

    [[nodiscard]] Status readProductId(
        std::uint16_t &product_id,
        std::uint32_t timeout_ms = 100) const;
    // Reconfiguration is rejected while streaming and leaves the sensor
    // unconfigured if any register transaction fails.
    [[nodiscard]] Status configure(
        Ov2710Mode mode,
        std::uint32_t timeout_ms = 100);
    // A software reset invalidates the active mode; call configure() again.
    [[nodiscard]] Status softwareReset(
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status startStreaming(
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status stopStreaming(
        std::uint32_t timeout_ms = 100);

    [[nodiscard]] Status setTestPattern(
        bool enabled,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setHorizontalMirror(
        bool enabled,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setVerticalFlip(
        bool enabled,
        std::uint32_t timeout_ms = 100) const;
    // Valid range is 2..235. Derived thresholds use integer truncation as in
    // the Espressif esp_cam_sensor 2.3.0 OV2710 reference implementation.
    [[nodiscard]] Status setAutoExposureTarget(
        std::uint8_t target,
        std::uint32_t timeout_ms = 100) const;
    // These volatile registers are read sequentially, not as an atomic frame
    // snapshot. exposure_raw is the sensor's 20-bit encoded exposure value.
    [[nodiscard]] Status readStatistics(
        Ov2710Statistics &statistics,
        std::uint32_t timeout_ms = 100) const;

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegister(
        std::uint16_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegister(
        std::uint16_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status updateRegisterBits(
        std::uint16_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    Delay &delay_;
    bool initialized_{};
    bool configured_{};
    bool streaming_{};
};
}
