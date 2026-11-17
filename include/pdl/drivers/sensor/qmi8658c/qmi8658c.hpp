/**
 * MIT License
 *
 * Copyright (c) 2026 Lewis He
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::sensor
{
enum class Qmi8658cMode : std::uint8_t
{
    accelerometer_only = 0x01,
    gyroscope_only = 0x02,
    accelerometer_and_gyroscope = 0x03,
};

enum class Qmi8658cAccelerometerRange : std::uint8_t
{
    g_2 = 0x00,
    g_4 = 0x10,
    g_8 = 0x20,
    g_16 = 0x30,
};

enum class Qmi8658cAccelerometerOdr : std::uint8_t
{
    hz_8000 = 0x00,
    hz_4000 = 0x01,
    hz_2000 = 0x02,
    hz_1000 = 0x03,
    hz_500 = 0x04,
    hz_250 = 0x05,
    hz_125 = 0x06,
    hz_62_5 = 0x07,
    hz_31_25 = 0x08,
    hz_128 = 0x0C,
    hz_21 = 0x0D,
    hz_11 = 0x0E,
    hz_3 = 0x0F,
};

enum class Qmi8658cGyroscopeRange : std::uint8_t
{
    dps_16 = 0x00,
    dps_32 = 0x10,
    dps_64 = 0x20,
    dps_128 = 0x30,
    dps_256 = 0x40,
    dps_512 = 0x50,
    dps_1024 = 0x60,
    dps_2048 = 0x70,
};

enum class Qmi8658cGyroscopeOdr : std::uint8_t
{
    hz_8000 = 0x00,
    hz_4000 = 0x01,
    hz_2000 = 0x02,
    hz_1000 = 0x03,
    hz_500 = 0x04,
    hz_250 = 0x05,
    hz_125 = 0x06,
    hz_62_5 = 0x07,
    hz_31_25 = 0x08,
};

struct Qmi8658cConfig
{
    Qmi8658cMode mode{Qmi8658cMode::accelerometer_and_gyroscope};
    Qmi8658cAccelerometerRange accelerometer_range{
        Qmi8658cAccelerometerRange::g_4};
    Qmi8658cAccelerometerOdr accelerometer_odr{
        Qmi8658cAccelerometerOdr::hz_125};
    Qmi8658cGyroscopeRange gyroscope_range{Qmi8658cGyroscopeRange::dps_512};
    Qmi8658cGyroscopeOdr gyroscope_odr{Qmi8658cGyroscopeOdr::hz_125};
};

struct Qmi8658cIdentity
{
    std::uint8_t chip_id{};
    std::uint8_t revision{};
};

struct Qmi8658cDataReady
{
    bool accelerometer{};
    bool gyroscope{};
};

struct Qmi8658cRawAxes
{
    std::int16_t x{};
    std::int16_t y{};
    std::int16_t z{};
};

struct Qmi8658cAxes
{
    float x{};
    float y{};
    float z{};
};

struct Qmi8658cMeasurement
{
    std::int16_t raw_temperature{};
    Qmi8658cRawAxes raw_acceleration{};
    Qmi8658cRawAxes raw_angular_rate{};
    float temperature_c{};
    Qmi8658cAxes acceleration_g{};
    Qmi8658cAxes angular_rate_dps{};
};

class Qmi8658c
{
public:
    static constexpr std::uint16_t lowI2cAddress = 0x6A;
    static constexpr std::uint16_t highI2cAddress = 0x6B;
    static constexpr std::uint16_t defaultI2cAddress = lowI2cAddress;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint8_t expectedChipId = 0x05;

    Qmi8658c(I2cDevice &device, Delay &delay) noexcept;

    [[nodiscard]] Status initialize(
        const Qmi8658cConfig &config = {},
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status configure(
        const Qmi8658cConfig &config,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setPowerEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100);
    // Restores the current configuration after the reset completes.
    [[nodiscard]] Status softwareReset(std::uint32_t timeout_ms = 100);

    [[nodiscard]] Status readIdentity(
        Qmi8658cIdentity &identity,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readDataReady(
        Qmi8658cDataReady &ready,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readMeasurement(
        Qmi8658cMeasurement &measurement,
        std::uint32_t timeout_ms = 100) const;

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status resetDevice(std::uint32_t timeout_ms);
    [[nodiscard]] Status readRegister(
        std::uint8_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readRegisters(
        std::uint8_t address,
        std::uint8_t *data,
        std::uint32_t size,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegister(
        std::uint8_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status updateRegisterBits(
        std::uint8_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    Delay &delay_;
    Qmi8658cConfig config_{};
    bool initialized_{};
};
}
