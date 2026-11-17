/*
 * Protocol ported from esp_lcd_touch_gt911.c:
 * SPDX-FileCopyrightText: 2015-2023 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 */
#include <pdl/drivers/touch/gt911/gt911.hpp>

#include <pdl/core/log.hpp>

#include "gt911_registers.hpp"

namespace
{
std::uint16_t littleEndian16(const std::uint8_t *bytes) noexcept
{
    return static_cast<std::uint16_t>(bytes[0]) |
           static_cast<std::uint16_t>(bytes[1] << 8U);
}
}

namespace pdl::touch
{
namespace reg = gt911_registers;

Gt911Touch::Gt911Touch(I2cDevice &device) noexcept : device_(device) {}

Status Gt911Touch::initialize(std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
        return status;

    std::array<std::uint8_t, 3> id{};
    status = readRegister(reg::productId, id.data(), id.size(), timeout_ms);
    // The supplied GT911 reference reads the three ASCII product digits.
    if (isOk(status) && id != std::array<std::uint8_t, 3>{'9', '1', '1'})
        status = Status::device_not_found;
    std::uint8_t version{};
    if (isOk(status))
        status = readRegister(reg::configVersion, &version, 1, timeout_ms);
    if (isError(status))
    {
        const Status cleanup = device_.deinitialize();
        if (isError(cleanup))
            PDL_LOGE("GT911 transport cleanup failed: %s", statusName(cleanup));
        PDL_LOGE("GT911 initialization failed: %s", statusName(status));
        return status;
    }

    initialized_ = true;
    PDL_LOGI("GT911 initialized, config version %u",
             static_cast<unsigned int>(version));
    return Status::ok;
}

Status Gt911Touch::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;
    const Status status = device_.deinitialize();
    if (isOk(status))
    {
        initialized_ = false;
        PDL_LOGI("GT911 deinitialized");
    }
    return status;
}

bool Gt911Touch::isInitialized() const noexcept { return initialized_; }

Status Gt911Touch::readProductId(
    std::array<std::uint8_t, 3> &id, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::array<std::uint8_t, 3> value{};
    const Status status = readRegister(
        reg::productId, value.data(), value.size(), timeout_ms);
    if (isOk(status))
        id = value;
    return status;
}

Status Gt911Touch::readConfigVersion(
    std::uint8_t &version, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint8_t value{};
    const Status status = readRegister(reg::configVersion, &value, 1, timeout_ms);
    if (isOk(status))
        version = value;
    return status;
}

Status Gt911Touch::readTouchData(
    Gt911TouchData &data, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint8_t report_status{};
    Status status = readRegister(reg::reportStatus, &report_status, 1, timeout_ms);
    if (isError(status))
        return status;
    if ((report_status & reg::readyMask) == 0U)
        return Status::busy;

    const std::uint8_t count = report_status & reg::countMask;
    // Acknowledge malformed/unsupported reports so they cannot hold INT
    // indefinitely. Key input is outside this touch-only API.
    if (count > Gt911TouchData::maximumPoints ||
        (report_status & reg::keyMask) != 0U)
    {
        status = writeRegisterByte(reg::reportStatus, 0, timeout_ms);
        if (isError(status))
            return status;
        return count > Gt911TouchData::maximumPoints
                   ? Status::invalid_data : Status::unsupported;
    }

    std::array<std::uint8_t, Gt911TouchData::maximumPoints * reg::pointBytes> bytes{};
    if (count > 0U)
    {
        status = readRegister(
            reg::firstPoint, bytes.data(), count * reg::pointBytes, timeout_ms);
        if (isError(status))
            return status;
    }
    status = writeRegisterByte(reg::reportStatus, 0, timeout_ms);
    if (isError(status))
        return status;

    Gt911TouchData parsed{};
    parsed.finger_count = count;
    for (std::size_t index = 0; index < count; ++index)
    {
        const auto *point = bytes.data() + index * reg::pointBytes;
        parsed.points[index].track_id = point[0];
        parsed.points[index].x = littleEndian16(point + 1);
        parsed.points[index].y = littleEndian16(point + 3);
        parsed.points[index].strength = littleEndian16(point + 5);
    }
    data = parsed;
    return Status::ok;
}

Status Gt911Touch::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    return timeout_ms == 0U ? Status::invalid_argument : Status::ok;
}

Status Gt911Touch::readRegister(
    std::uint16_t address, std::uint8_t *data, std::size_t size,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t command[]{
        static_cast<std::uint8_t>(address >> 8U),
        static_cast<std::uint8_t>(address)};
    return device_.writeRead(command, sizeof(command), data, size, timeout_ms);
}

Status Gt911Touch::writeRegisterByte(
    std::uint16_t address, std::uint8_t value, std::uint32_t timeout_ms) const
{
    const std::uint8_t command[]{
        static_cast<std::uint8_t>(address >> 8U),
        static_cast<std::uint8_t>(address), value};
    return device_.write(command, sizeof(command), timeout_ms);
}
}
