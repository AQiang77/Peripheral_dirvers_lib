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
enum class Qmc6309OperationMode : std::uint8_t
{
    suspend = 0x00,
    normal = 0x01,
    single_measurement = 0x02,
    continuous_measurement = 0x03,
};

enum class Qmc6309Range : std::uint8_t
{
    gauss_32 = 0x00,
    gauss_16 = 0x04,
    gauss_8 = 0x08,
};

enum class Qmc6309OutputDataRate : std::uint8_t
{
    hz_1 = 0x00,
    hz_10 = 0x10,
    hz_50 = 0x20,
    hz_100 = 0x30,
    hz_200 = 0x40,
};

enum class Qmc6309Oversampling : std::uint8_t
{
    x8 = 0x00,
    x4 = 0x08,
    x2 = 0x10,
    x1 = 0x18,
};

enum class Qmc6309LowPassFilter : std::uint8_t
{
    x1 = 0x00,
    x2 = 0x20,
    x4 = 0x40,
    x8 = 0x60,
    x16 = 0x80,
};

enum class Qmc6309SetResetMode : std::uint8_t
{
    set_and_reset_enabled = 0x00,
    set_only_enabled = 0x01,
    set_and_reset_disabled = 0x03,
};

struct Qmc6309Config
{
    Qmc6309OperationMode mode{Qmc6309OperationMode::suspend};
    Qmc6309Range range{Qmc6309Range::gauss_8};
    Qmc6309OutputDataRate output_data_rate{Qmc6309OutputDataRate::hz_50};
    Qmc6309Oversampling oversampling{Qmc6309Oversampling::x8};
};

struct Qmc6309Status
{
    bool data_ready{};
    bool overflow{};
    bool self_test_ready{};
    bool nvm_ready{};
    bool nvm_load_done{};
};

struct Qmc6309Measurement
{
    std::int16_t raw_x{};
    std::int16_t raw_y{};
    std::int16_t raw_z{};
    float x_gauss{};
    float y_gauss{};
    float z_gauss{};
    bool overflow{};
};

struct Qmc6309SelfTestResult
{
    std::int8_t x{};
    std::int8_t y{};
    std::int8_t z{};
    bool passed{};
};

class Qmc6309
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x7C;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint8_t expectedChipId = 0x90;

    Qmc6309(I2cDevice &device, Delay &delay) noexcept;

    [[nodiscard]] Status initialize(
        const Qmc6309Config &config = {},
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status configure(
        const Qmc6309Config &config,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setOperationMode(
        Qmc6309OperationMode mode,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setRange(
        Qmc6309Range range,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setOutputDataRate(
        Qmc6309OutputDataRate output_data_rate,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setOversampling(
        Qmc6309Oversampling oversampling,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setLowPassFilter(
        Qmc6309LowPassFilter filter,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setSetResetMode(
        Qmc6309SetResetMode mode,
        std::uint32_t timeout_ms = 100);

    [[nodiscard]] Status readChipId(
        std::uint8_t &chip_id,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readStatus(
        Qmc6309Status &status,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status isDataReady(
        bool &ready,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readMeasurement(
        Qmc6309Measurement &measurement,
        std::uint32_t timeout_ms = 100);

    [[nodiscard]] Status softwareReset(std::uint32_t timeout_ms = 100);
    // Out-of-range test data fills result and returns invalid_data.
    [[nodiscard]] Status selfTest(
        Qmc6309SelfTestResult &result,
        std::uint32_t timeout_ms = 100);

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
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
    Qmc6309Config config_{};
    bool initialized_{};
    bool data_ready_latched_{};
    bool overflow_latched_{};
};
}
