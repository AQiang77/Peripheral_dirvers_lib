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
#include <pdl/drivers/sensor/qmc6309/qmc6309.hpp>

#include <pdl/core/log.hpp>

#include "qmc6309_registers.hpp"

namespace
{
namespace reg = pdl::sensor::qmc6309_registers;

using pdl::sensor::Qmc6309Config;
using pdl::sensor::Qmc6309OperationMode;
using pdl::sensor::Qmc6309OutputDataRate;
using pdl::sensor::Qmc6309Oversampling;
using pdl::sensor::Qmc6309Range;

bool isValidOperationMode(Qmc6309OperationMode mode) noexcept
{
    switch (mode)
    {
    case Qmc6309OperationMode::suspend:
    case Qmc6309OperationMode::normal:
    case Qmc6309OperationMode::single_measurement:
    case Qmc6309OperationMode::continuous_measurement:
        return true;
    default:
        return false;
    }
}

bool isValidRange(Qmc6309Range range) noexcept
{
    switch (range)
    {
    case Qmc6309Range::gauss_32:
    case Qmc6309Range::gauss_16:
    case Qmc6309Range::gauss_8:
        return true;
    default:
        return false;
    }
}

bool isValidOutputDataRate(Qmc6309OutputDataRate output_data_rate) noexcept
{
    switch (output_data_rate)
    {
    case Qmc6309OutputDataRate::hz_1:
    case Qmc6309OutputDataRate::hz_10:
    case Qmc6309OutputDataRate::hz_50:
    case Qmc6309OutputDataRate::hz_100:
    case Qmc6309OutputDataRate::hz_200:
        return true;
    default:
        return false;
    }
}

bool isValidOversampling(Qmc6309Oversampling oversampling) noexcept
{
    switch (oversampling)
    {
    case Qmc6309Oversampling::x8:
    case Qmc6309Oversampling::x4:
    case Qmc6309Oversampling::x2:
    case Qmc6309Oversampling::x1:
        return true;
    default:
        return false;
    }
}

bool isValidConfig(const Qmc6309Config &config) noexcept
{
    return isValidOperationMode(config.mode) &&
           isValidRange(config.range) &&
           isValidOutputDataRate(config.output_data_rate) &&
           isValidOversampling(config.oversampling);
}

float sensitivityForRange(Qmc6309Range range) noexcept
{
    switch (range)
    {
    case Qmc6309Range::gauss_32:
        return 0.001F;
    case Qmc6309Range::gauss_16:
        return 0.0005F;
    case Qmc6309Range::gauss_8:
        return 0.00025F;
    default:
        return 0.0F;
    }
}
}

namespace pdl::sensor
{
Qmc6309::Qmc6309(I2cDevice &device, Delay &delay) noexcept
    : device_(device), delay_(delay)
{
}

Status Qmc6309::initialize(
    const Qmc6309Config &config,
    std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0U || !isValidConfig(config))
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize QMC6309 transport: %s", statusName(status));
        return status;
    }
    initialized_ = true;

    const auto fail = [this](Status failure) {
        const Status cleanup_status = device_.deinitialize();
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "Failed to clean up QMC6309 transport: %s",
                statusName(cleanup_status));
        }
        initialized_ = false;
        data_ready_latched_ = false;
        overflow_latched_ = false;
        return failure;
    };

    status = softwareReset(timeout_ms);
    if (isError(status))
        return fail(status);
    delay_.delayMilliseconds(20);

    std::uint8_t chip_id{};
    status = readChipId(chip_id, timeout_ms);
    if (isError(status))
        return fail(status);
    if (chip_id != expectedChipId)
    {
        PDL_LOGE(
            "Unexpected QMC6309 chip ID: 0x%02X",
            static_cast<unsigned int>(chip_id));
        return fail(Status::device_not_found);
    }

    status = configure(config, timeout_ms);
    if (isError(status))
    {
        PDL_LOGE("QMC6309 configuration failed: %s", statusName(status));
        return fail(status);
    }

    PDL_LOGI(
        "QMC6309 initialized: chip ID=0x%02X",
        static_cast<unsigned int>(chip_id));
    return Status::ok;
}

Status Qmc6309::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    const Status status = device_.deinitialize();
    if (isError(status))
        return status;

    initialized_ = false;
    data_ready_latched_ = false;
    overflow_latched_ = false;
    PDL_LOGI("QMC6309 deinitialized");
    return Status::ok;
}

bool Qmc6309::isInitialized() const noexcept
{
    return initialized_;
}

Status Qmc6309::configure(
    const Qmc6309Config &config,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidConfig(config))
        return Status::invalid_argument;

    Status status = setOperationMode(config.mode, timeout_ms);
    if (isOk(status))
        status = setRange(config.range, timeout_ms);
    if (isOk(status))
        status = setOutputDataRate(config.output_data_rate, timeout_ms);
    if (isOk(status))
        status = setOversampling(config.oversampling, timeout_ms);
    return status;
}

Status Qmc6309::setOperationMode(
    Qmc6309OperationMode mode,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidOperationMode(mode))
        return Status::invalid_argument;

    const Status status = updateRegisterBits(
        reg::command_1,
        reg::command_1_mode_mask,
        static_cast<std::uint8_t>(mode),
        timeout_ms);
    if (isOk(status))
        config_.mode = mode;
    return status;
}

Status Qmc6309::setRange(Qmc6309Range range, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidRange(range))
        return Status::invalid_argument;

    const Status status = updateRegisterBits(
        reg::command_2,
        reg::command_2_range_mask,
        static_cast<std::uint8_t>(range),
        timeout_ms);
    if (isOk(status))
        config_.range = range;
    return status;
}

Status Qmc6309::setOutputDataRate(
    Qmc6309OutputDataRate output_data_rate,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidOutputDataRate(output_data_rate))
        return Status::invalid_argument;

    const Status status = updateRegisterBits(
        reg::command_1,
        reg::command_1_output_data_rate_mask,
        static_cast<std::uint8_t>(output_data_rate),
        timeout_ms);
    if (isOk(status))
        config_.output_data_rate = output_data_rate;
    return status;
}

Status Qmc6309::setOversampling(
    Qmc6309Oversampling oversampling,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidOversampling(oversampling))
        return Status::invalid_argument;

    const Status status = updateRegisterBits(
        reg::command_1,
        reg::command_1_oversampling_mask,
        static_cast<std::uint8_t>(oversampling),
        timeout_ms);
    if (isOk(status))
        config_.oversampling = oversampling;
    return status;
}

Status Qmc6309::setLowPassFilter(
    Qmc6309LowPassFilter filter,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    switch (filter)
    {
    case Qmc6309LowPassFilter::x1:
    case Qmc6309LowPassFilter::x2:
    case Qmc6309LowPassFilter::x4:
    case Qmc6309LowPassFilter::x8:
    case Qmc6309LowPassFilter::x16:
        break;
    default:
        return Status::invalid_argument;
    }

    return updateRegisterBits(
        reg::command_1,
        reg::command_1_low_pass_filter_mask,
        static_cast<std::uint8_t>(filter),
        timeout_ms);
}

Status Qmc6309::setSetResetMode(
    Qmc6309SetResetMode mode,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    switch (mode)
    {
    case Qmc6309SetResetMode::set_and_reset_enabled:
    case Qmc6309SetResetMode::set_only_enabled:
    case Qmc6309SetResetMode::set_and_reset_disabled:
        break;
    default:
        return Status::invalid_argument;
    }

    return updateRegisterBits(
        reg::command_2,
        reg::command_2_set_reset_mask,
        static_cast<std::uint8_t>(mode),
        timeout_ms);
}

Status Qmc6309::readChipId(
    std::uint8_t &chip_id,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegister(reg::chip_id, value, timeout_ms);
    if (isOk(status))
        chip_id = value;
    return status;
}

Status Qmc6309::readStatus(
    Qmc6309Status &status,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status result = readRegister(reg::status, value, timeout_ms);
    if (isError(result))
        return result;

    Qmc6309Status decoded{};
    decoded.data_ready = (value & reg::status_data_ready) != 0U;
    decoded.overflow = (value & reg::status_overflow) != 0U;
    decoded.self_test_ready = (value & reg::status_self_test_ready) != 0U;
    decoded.nvm_ready = (value & reg::status_nvm_ready) != 0U;
    decoded.nvm_load_done = (value & reg::status_nvm_load_done) != 0U;
    data_ready_latched_ = data_ready_latched_ || decoded.data_ready;
    overflow_latched_ = overflow_latched_ || decoded.overflow;
    status = decoded;
    return Status::ok;
}

Status Qmc6309::isDataReady(bool &ready, std::uint32_t timeout_ms)
{
    Qmc6309Status status{};
    const Status result = readStatus(status, timeout_ms);
    if (isOk(result))
        ready = data_ready_latched_;
    return result;
}

Status Qmc6309::readMeasurement(
    Qmc6309Measurement &measurement,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    if (!data_ready_latched_)
    {
        Qmc6309Status sensor_status{};
        const Status status = readStatus(sensor_status, timeout_ms);
        if (isError(status))
            return status;
    }
    if (!data_ready_latched_)
        return Status::busy;

    std::uint8_t data[6]{};
    const Status status = readRegisters(
        reg::data_x_lsb,
        data,
        sizeof(data),
        timeout_ms);
    if (isError(status))
        return status;

    Qmc6309Measurement value{};
    value.raw_x = static_cast<std::int16_t>(
        (static_cast<std::uint16_t>(data[1]) << 8U) | data[0]);
    value.raw_y = static_cast<std::int16_t>(
        (static_cast<std::uint16_t>(data[3]) << 8U) | data[2]);
    value.raw_z = static_cast<std::int16_t>(
        (static_cast<std::uint16_t>(data[5]) << 8U) | data[4]);

    const float sensitivity = sensitivityForRange(config_.range);
    if (sensitivity == 0.0F)
        return Status::internal_error;
    value.x_gauss = static_cast<float>(value.raw_x) * sensitivity;
    value.y_gauss = static_cast<float>(value.raw_y) * sensitivity;
    value.z_gauss = static_cast<float>(value.raw_z) * sensitivity;
    value.overflow = overflow_latched_;

    measurement = value;
    data_ready_latched_ = false;
    overflow_latched_ = false;
    return Status::ok;
}

Status Qmc6309::softwareReset(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    Status status = updateRegisterBits(
        reg::command_2,
        reg::command_2_software_reset,
        reg::command_2_software_reset,
        timeout_ms);
    if (isError(status))
        return status;

    delay_.delayMilliseconds(10);
    status = updateRegisterBits(
        reg::command_2,
        reg::command_2_software_reset,
        0U,
        timeout_ms);
    if (isOk(status))
    {
        data_ready_latched_ = false;
        overflow_latched_ = false;
    }
    return status;
}

Status Qmc6309::selfTest(
    Qmc6309SelfTestResult &result,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    const Qmc6309OperationMode previous_mode = config_.mode;
    bool restore_mode = false;
    Status operation_status = setOperationMode(
        Qmc6309OperationMode::suspend,
        timeout_ms);
    if (isOk(operation_status))
    {
        restore_mode = true;
        operation_status = setOperationMode(
            Qmc6309OperationMode::continuous_measurement,
            timeout_ms);
    }
    if (isOk(operation_status))
    {
        delay_.delayMilliseconds(20);
        operation_status = writeRegister(
            reg::self_test_control,
            reg::self_test_command,
            timeout_ms);
    }
    if (isOk(operation_status))
        delay_.delayMilliseconds(1);

    std::uint8_t status_register{};
    if (isOk(operation_status))
        operation_status = readRegister(reg::status, status_register, timeout_ms);
    if (isOk(operation_status) &&
        (status_register & reg::status_self_test_ready) == 0U)
    {
        operation_status = Status::busy;
    }

    Qmc6309SelfTestResult value{};
    std::uint8_t raw_x{};
    std::uint8_t raw_y{};
    std::uint8_t raw_z{};
    if (isOk(operation_status))
        operation_status = readRegister(reg::self_test_x, raw_x, timeout_ms);
    if (isOk(operation_status))
        operation_status = readRegister(reg::self_test_x + 1U, raw_y, timeout_ms);
    if (isOk(operation_status))
        operation_status = readRegister(reg::self_test_x + 2U, raw_z, timeout_ms);
    if (isOk(operation_status))
    {
        value.x = static_cast<std::int8_t>(raw_x);
        value.y = static_cast<std::int8_t>(raw_y);
        value.z = static_cast<std::int8_t>(raw_z);
        value.passed = value.x >= -50 && value.x <= -1 &&
                       value.y >= -50 && value.y <= -1 &&
                       value.z >= -50 && value.z <= -1;
        if (!value.passed)
            operation_status = Status::invalid_data;
    }

    if (restore_mode)
    {
        const Status restore_status = setOperationMode(previous_mode, timeout_ms);
        if (isError(restore_status) &&
            (isOk(operation_status) || operation_status == Status::invalid_data))
        {
            operation_status = restore_status;
        }
    }

    if (isOk(operation_status) || operation_status == Status::invalid_data)
        result = value;
    if (isError(operation_status))
    {
        PDL_LOGE("QMC6309 self-test failed: %s", statusName(operation_status));
    }
    return operation_status;
}

Status Qmc6309::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    return timeout_ms == 0U ? Status::invalid_argument : Status::ok;
}

Status Qmc6309::readRegister(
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

Status Qmc6309::readRegisters(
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

Status Qmc6309::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Qmc6309::updateRegisterBits(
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
