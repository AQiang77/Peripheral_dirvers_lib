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
#include <pdl/drivers/sensor/qmi8658c/qmi8658c.hpp>

#include <pdl/core/log.hpp>

#include "qmi8658c_registers.hpp"

namespace
{
namespace reg = pdl::sensor::qmi8658c_registers;

using pdl::sensor::Qmi8658cAccelerometerOdr;
using pdl::sensor::Qmi8658cAccelerometerRange;
using pdl::sensor::Qmi8658cConfig;
using pdl::sensor::Qmi8658cGyroscopeOdr;
using pdl::sensor::Qmi8658cGyroscopeRange;
using pdl::sensor::Qmi8658cMode;
using pdl::sensor::Qmi8658cRawAxes;

constexpr std::uint32_t resetPollIntervalMs = 10;
constexpr std::uint32_t resetTimeoutMs = 500;
constexpr float temperatureSensitivity = 256.0F;

bool isValidMode(Qmi8658cMode mode) noexcept
{
    switch (mode)
    {
    case Qmi8658cMode::accelerometer_only:
    case Qmi8658cMode::gyroscope_only:
    case Qmi8658cMode::accelerometer_and_gyroscope:
        return true;
    default:
        return false;
    }
}

bool isValidAccelerometerRange(Qmi8658cAccelerometerRange range) noexcept
{
    switch (range)
    {
    case Qmi8658cAccelerometerRange::g_2:
    case Qmi8658cAccelerometerRange::g_4:
    case Qmi8658cAccelerometerRange::g_8:
    case Qmi8658cAccelerometerRange::g_16:
        return true;
    default:
        return false;
    }
}

bool isValidAccelerometerOdr(Qmi8658cAccelerometerOdr odr) noexcept
{
    switch (odr)
    {
    case Qmi8658cAccelerometerOdr::hz_8000:
    case Qmi8658cAccelerometerOdr::hz_4000:
    case Qmi8658cAccelerometerOdr::hz_2000:
    case Qmi8658cAccelerometerOdr::hz_1000:
    case Qmi8658cAccelerometerOdr::hz_500:
    case Qmi8658cAccelerometerOdr::hz_250:
    case Qmi8658cAccelerometerOdr::hz_125:
    case Qmi8658cAccelerometerOdr::hz_62_5:
    case Qmi8658cAccelerometerOdr::hz_31_25:
    case Qmi8658cAccelerometerOdr::hz_128:
    case Qmi8658cAccelerometerOdr::hz_21:
    case Qmi8658cAccelerometerOdr::hz_11:
    case Qmi8658cAccelerometerOdr::hz_3:
        return true;
    default:
        return false;
    }
}

bool isValidGyroscopeRange(Qmi8658cGyroscopeRange range) noexcept
{
    switch (range)
    {
    case Qmi8658cGyroscopeRange::dps_16:
    case Qmi8658cGyroscopeRange::dps_32:
    case Qmi8658cGyroscopeRange::dps_64:
    case Qmi8658cGyroscopeRange::dps_128:
    case Qmi8658cGyroscopeRange::dps_256:
    case Qmi8658cGyroscopeRange::dps_512:
    case Qmi8658cGyroscopeRange::dps_1024:
    case Qmi8658cGyroscopeRange::dps_2048:
        return true;
    default:
        return false;
    }
}

bool isValidGyroscopeOdr(Qmi8658cGyroscopeOdr odr) noexcept
{
    switch (odr)
    {
    case Qmi8658cGyroscopeOdr::hz_8000:
    case Qmi8658cGyroscopeOdr::hz_4000:
    case Qmi8658cGyroscopeOdr::hz_2000:
    case Qmi8658cGyroscopeOdr::hz_1000:
    case Qmi8658cGyroscopeOdr::hz_500:
    case Qmi8658cGyroscopeOdr::hz_250:
    case Qmi8658cGyroscopeOdr::hz_125:
    case Qmi8658cGyroscopeOdr::hz_62_5:
    case Qmi8658cGyroscopeOdr::hz_31_25:
        return true;
    default:
        return false;
    }
}

bool isValidConfig(const Qmi8658cConfig &config) noexcept
{
    return isValidMode(config.mode) &&
           isValidAccelerometerRange(config.accelerometer_range) &&
           isValidAccelerometerOdr(config.accelerometer_odr) &&
           isValidGyroscopeRange(config.gyroscope_range) &&
           isValidGyroscopeOdr(config.gyroscope_odr);
}

float accelerometerSensitivity(Qmi8658cAccelerometerRange range) noexcept
{
    switch (range)
    {
    case Qmi8658cAccelerometerRange::g_2:
        return 16384.0F;
    case Qmi8658cAccelerometerRange::g_4:
        return 8192.0F;
    case Qmi8658cAccelerometerRange::g_8:
        return 4096.0F;
    case Qmi8658cAccelerometerRange::g_16:
        return 2048.0F;
    default:
        return 0.0F;
    }
}

float gyroscopeSensitivity(Qmi8658cGyroscopeRange range) noexcept
{
    switch (range)
    {
    case Qmi8658cGyroscopeRange::dps_16:
        return 2048.0F;
    case Qmi8658cGyroscopeRange::dps_32:
        return 1024.0F;
    case Qmi8658cGyroscopeRange::dps_64:
        return 512.0F;
    case Qmi8658cGyroscopeRange::dps_128:
        return 256.0F;
    case Qmi8658cGyroscopeRange::dps_256:
        return 128.0F;
    case Qmi8658cGyroscopeRange::dps_512:
        return 64.0F;
    case Qmi8658cGyroscopeRange::dps_1024:
        return 32.0F;
    case Qmi8658cGyroscopeRange::dps_2048:
        return 16.0F;
    default:
        return 0.0F;
    }
}

std::int16_t decodeSigned16(std::uint8_t lsb, std::uint8_t msb) noexcept
{
    return static_cast<std::int16_t>(
        (static_cast<std::uint16_t>(msb) << 8U) | lsb);
}

Qmi8658cRawAxes decodeAxes(const std::uint8_t *data) noexcept
{
    return {
        decodeSigned16(data[0], data[1]),
        decodeSigned16(data[2], data[3]),
        decodeSigned16(data[4], data[5]),
    };
}
}

namespace pdl::sensor
{
Qmi8658c::Qmi8658c(I2cDevice &device, Delay &delay) noexcept
    : device_(device), delay_(delay)
{
}

Status Qmi8658c::initialize(
    const Qmi8658cConfig &config,
    std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0U || !isValidConfig(config))
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize QMI8658C transport: %s", statusName(status));
        return status;
    }
    initialized_ = true;

    const auto fail = [this](Status failure) {
        const Status cleanup_status = device_.deinitialize();
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "Failed to clean up QMI8658C transport: %s",
                statusName(cleanup_status));
        }
        initialized_ = false;
        return failure;
    };

    status = resetDevice(timeout_ms);
    if (isError(status))
        return fail(status);

    Qmi8658cIdentity identity{};
    status = readIdentity(identity, timeout_ms);
    if (isError(status))
        return fail(status);
    if (identity.chip_id != expectedChipId)
    {
        PDL_LOGE(
            "Unexpected QMI8658C chip ID: 0x%02X",
            static_cast<unsigned int>(identity.chip_id));
        return fail(Status::device_not_found);
    }

    status = updateRegisterBits(
        reg::control_1,
        reg::control_1_initialization_mask,
        reg::control_1_initialization_value,
        timeout_ms);
    if (isError(status))
        return fail(status);

    status = configure(config, timeout_ms);
    if (isError(status))
    {
        PDL_LOGE("QMI8658C configuration failed: %s", statusName(status));
        return fail(status);
    }

    PDL_LOGI(
        "QMI8658C initialized: chip ID=0x%02X, revision=0x%02X",
        static_cast<unsigned int>(identity.chip_id),
        static_cast<unsigned int>(identity.revision));
    return Status::ok;
}

Status Qmi8658c::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    const Status status = device_.deinitialize();
    if (isError(status))
        return status;

    initialized_ = false;
    PDL_LOGI("QMI8658C deinitialized");
    return Status::ok;
}

bool Qmi8658c::isInitialized() const noexcept
{
    return initialized_;
}

Status Qmi8658c::configure(
    const Qmi8658cConfig &config,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidConfig(config))
        return Status::invalid_argument;

    const std::uint8_t accelerometer_value = static_cast<std::uint8_t>(
        static_cast<std::uint8_t>(config.accelerometer_range) |
        static_cast<std::uint8_t>(config.accelerometer_odr));
    Status status = updateRegisterBits(
        reg::control_2,
        reg::control_2_config_mask,
        accelerometer_value,
        timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t gyroscope_value = static_cast<std::uint8_t>(
        static_cast<std::uint8_t>(config.gyroscope_range) |
        static_cast<std::uint8_t>(config.gyroscope_odr));
    status = updateRegisterBits(
        reg::control_3,
        reg::control_3_config_mask,
        gyroscope_value,
        timeout_ms);
    if (isError(status))
        return status;

    status = updateRegisterBits(
        reg::control_7,
        reg::control_7_config_mask,
        static_cast<std::uint8_t>(config.mode),
        timeout_ms);
    if (isOk(status))
        config_ = config;
    return status;
}

Status Qmi8658c::setPowerEnabled(bool enabled, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    if (enabled)
    {
        Status status = updateRegisterBits(
            reg::control_1,
            reg::control_1_oscillator_disable,
            0U,
            timeout_ms);
        if (isError(status))
            return status;
        status = updateRegisterBits(
            reg::control_7,
            reg::control_7_config_mask,
            static_cast<std::uint8_t>(config_.mode),
            timeout_ms);
        if (isOk(status))
            PDL_LOGI("QMI8658C powered on");
        return status;
    }

    Status status = updateRegisterBits(
        reg::control_7,
        reg::control_7_mode_mask,
        0U,
        timeout_ms);
    if (isError(status))
        return status;
    status = updateRegisterBits(
        reg::control_1,
        reg::control_1_oscillator_disable,
        reg::control_1_oscillator_disable,
        timeout_ms);
    if (isOk(status))
        PDL_LOGI("QMI8658C powered down");
    return status;
}

Status Qmi8658c::softwareReset(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    Status status = resetDevice(timeout_ms);
    if (isError(status))
        return status;

    status = updateRegisterBits(
        reg::control_1,
        reg::control_1_initialization_mask,
        reg::control_1_initialization_value,
        timeout_ms);
    if (isError(status))
        return status;

    status = configure(config_, timeout_ms);
    if (isOk(status))
        PDL_LOGI("QMI8658C reset and configuration restored");
    return status;
}

Status Qmi8658c::resetDevice(std::uint32_t timeout_ms)
{
    Status status = writeRegister(
        reg::reset,
        reg::reset_command,
        timeout_ms);
    if (isError(status))
        return status;

    Status last_status = Status::ok;
    for (std::uint32_t elapsed = 0;
         elapsed < resetTimeoutMs;
         elapsed += resetPollIntervalMs)
    {
        delay_.delayMilliseconds(resetPollIntervalMs);
        std::uint8_t result{};
        last_status = readRegister(reg::reset_result, result, timeout_ms);
        if (isOk(last_status) && result == reg::reset_done)
            return Status::ok;
    }

    if (isError(last_status))
        return last_status;
    PDL_LOGE("QMI8658C reset timed out");
    return Status::timeout;
}

Status Qmi8658c::readIdentity(
    Qmi8658cIdentity &identity,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    Qmi8658cIdentity value{};
    Status status = readRegister(reg::who_am_i, value.chip_id, timeout_ms);
    if (isError(status))
        return status;
    status = readRegister(reg::revision, value.revision, timeout_ms);
    if (isOk(status))
        identity = value;
    return status;
}

Status Qmi8658c::readDataReady(
    Qmi8658cDataReady &ready,
    std::uint32_t timeout_ms) const
{
    const Status state = checkReady(timeout_ms);
    if (isError(state))
        return state;

    std::uint8_t raw{};
    const Status status = readRegister(reg::status_0, raw, timeout_ms);
    if (isError(status))
        return status;

    Qmi8658cDataReady value{};
    value.accelerometer =
        (raw & reg::status_0_accelerometer_ready) != 0U;
    value.gyroscope = (raw & reg::status_0_gyroscope_ready) != 0U;
    ready = value;
    return Status::ok;
}

Status Qmi8658c::readMeasurement(
    Qmi8658cMeasurement &measurement,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t raw[14]{};
    const Status status = readRegisters(
        reg::temperature_lsb,
        raw,
        sizeof(raw),
        timeout_ms);
    if (isError(status))
        return status;

    const float accelerometer_sensitivity =
        accelerometerSensitivity(config_.accelerometer_range);
    const float gyroscope_sensitivity =
        gyroscopeSensitivity(config_.gyroscope_range);
    if (accelerometer_sensitivity == 0.0F || gyroscope_sensitivity == 0.0F)
        return Status::internal_error;

    Qmi8658cMeasurement value{};
    value.raw_temperature = decodeSigned16(raw[0], raw[1]);
    value.raw_acceleration = decodeAxes(&raw[2]);
    value.raw_angular_rate = decodeAxes(&raw[8]);
    value.temperature_c =
        static_cast<float>(value.raw_temperature) / temperatureSensitivity;
    value.acceleration_g.x =
        static_cast<float>(value.raw_acceleration.x) / accelerometer_sensitivity;
    value.acceleration_g.y =
        static_cast<float>(value.raw_acceleration.y) / accelerometer_sensitivity;
    value.acceleration_g.z =
        static_cast<float>(value.raw_acceleration.z) / accelerometer_sensitivity;
    value.angular_rate_dps.x =
        static_cast<float>(value.raw_angular_rate.x) / gyroscope_sensitivity;
    value.angular_rate_dps.y =
        static_cast<float>(value.raw_angular_rate.y) / gyroscope_sensitivity;
    value.angular_rate_dps.z =
        static_cast<float>(value.raw_angular_rate.z) / gyroscope_sensitivity;

    measurement = value;
    return Status::ok;
}

Status Qmi8658c::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    return timeout_ms == 0U ? Status::invalid_argument : Status::ok;
}

Status Qmi8658c::readRegister(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t result{};
    const Status status = device_.writeRead(
        &address,
        sizeof(address),
        &result,
        sizeof(result),
        timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Qmi8658c::readRegisters(
    std::uint8_t address,
    std::uint8_t *data,
    std::uint32_t size,
    std::uint32_t timeout_ms) const
{
    return device_.writeRead(
        &address,
        sizeof(address),
        data,
        size,
        timeout_ms);
}

Status Qmi8658c::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Qmi8658c::updateRegisterBits(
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
}
