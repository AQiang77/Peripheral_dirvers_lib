#include <pdl/drivers/led/aw21009/aw21009.hpp>

#include <algorithm>

#include <pdl/core/log.hpp>

#include "aw21009_registers.hpp"

namespace pdl::led
{
namespace reg = aw21009_registers;

Status Aw21009::initialize(const Aw21009Config &config, std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0 || config.channel_count == 0 || config.channel_count > maxChannels)
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
        return status;

    status = configure(config, timeout_ms);
    if (isError(status))
    {
        PDL_LOGE("AW21009 configuration failed: %s", statusName(status));
        const Status cleanup = device_.deinitialize();
        if (isError(cleanup))
            PDL_LOGE("AW21009 cleanup failed: %s", statusName(cleanup));
        return status;
    }

    channel_count_ = config.channel_count;
    initialized_ = true;
    PDL_LOGI("AW21009 initialized: %u channels", static_cast<unsigned>(channel_count_));
    return Status::ok;
}

Status Aw21009::configure(const Aw21009Config &config, std::uint32_t timeout_ms)
{
    std::uint8_t id{};
    Status status = readRegister(reg::reset, id, timeout_ms);
    if (isError(status))
        return status;
    if (id != reg::chip_id)
    {
        PDL_LOGE("Unexpected AW21009 ID: 0x%02X", static_cast<unsigned>(id));
        return Status::device_not_found;
    }

    status = writeRegister(reg::reset, 0, timeout_ms);
    if (isError(status))
        return status;
    // A one-tick sleep can end almost immediately. Request two 10 ms
    // ticks on a 100 Hz scheduler for both startup waits (V1.3, pp. 8-9).
    constexpr std::uint32_t startupGuardMs = 20;
    delay_.delayMilliseconds(startupGuardMs); // Reset requires at least 2 ms.

    status = updateBits(reg::gcr2, reg::mode_mask, reg::fast_brightness, timeout_ms);
    if (isOk(status))
        status = updateBits(reg::gcr, reg::pwm_mask | reg::chip_enable,
                            reg::pwm_12bit | reg::chip_enable, timeout_ms);
    if (isError(status))
        return status;
    delay_.delayMilliseconds(startupGuardMs); // Oscillator requires 200 us.

    std::uint8_t control{};
    status = readRegister(reg::gcr, control, timeout_ms);
    if (isError(status))
        return status;
    if ((control & (reg::pwm_mask | reg::chip_enable)) != (reg::pwm_12bit | reg::chip_enable))
        return Status::invalid_data;

    // Keep GCC at its reset value until the initial off state is latched.
    std::uint8_t scales[1 + maxChannels]{reg::sl00};
    std::fill_n(scales + 1, config.channel_count, 0xFF);
    status = device_.write(scales, 1 + config.channel_count, timeout_ms);
    if (isOk(status))
        status = writeBrightness(1, config.channel_count, 0, timeout_ms);
    if (isOk(status))
        status = writeRegister(reg::gccr, config.global_current, timeout_ms);
    return status;
}

Status Aw21009::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;
    const Status status = device_.deinitialize();
    if (isOk(status))
    {
        initialized_ = false;
        channel_count_ = 0;
        PDL_LOGI("AW21009 deinitialized");
    }
    return status;
}

Status Aw21009::setLedBrightness(
    std::uint8_t led, std::uint16_t brightness, std::uint32_t timeout_ms)
{
    if (!initialized_)
        return Status::not_initialized;
    if (led == 0 || led > channel_count_ || brightness > maxBrightness || timeout_ms == 0)
        return Status::invalid_argument;
    return writeBrightness(led, 1, brightness, timeout_ms);
}

Status Aw21009::setAllBrightness(std::uint16_t brightness, std::uint32_t timeout_ms)
{
    if (!initialized_)
        return Status::not_initialized;
    if (brightness > maxBrightness || timeout_ms == 0)
        return Status::invalid_argument;
    return writeBrightness(1, channel_count_, brightness, timeout_ms);
}

Status Aw21009::setGlobalCurrent(std::uint8_t code, std::uint32_t timeout_ms)
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0)
        return Status::invalid_argument;
    return writeRegister(reg::gccr, code, timeout_ms);
}

Status Aw21009::setChannelScale(std::uint8_t led, std::uint8_t code, std::uint32_t timeout_ms)
{
    if (!initialized_)
        return Status::not_initialized;
    if (led == 0 || led > channel_count_ || timeout_ms == 0)
        return Status::invalid_argument;
    return writeRegister(reg::sl00 + led - 1, code, timeout_ms);
}

Status Aw21009::writeBrightness(
    std::uint8_t first, std::uint8_t count, std::uint16_t brightness, std::uint32_t timeout_ms)
{
    // Sequential I2C access (V1.3, p. 17). Preserve the upper nibble of BRxxH.
    std::uint8_t data[1 + 2 * maxChannels]{};
    data[0] = static_cast<std::uint8_t>(reg::br00l + 2 * (first - 1));
    const std::size_t size = 2 * count;
    Status status = device_.writeRead(data, 1, data + 1, size, timeout_ms);
    if (isError(status))
        return status;
    for (std::size_t i = 1; i <= size; i += 2)
    {
        data[i] = static_cast<std::uint8_t>(brightness);
        data[i + 1] = static_cast<std::uint8_t>((data[i + 1] & 0xF0) | (brightness >> 8));
    }
    status = device_.write(data, size + 1, timeout_ms);
    if (isError(status))
        return status;
    return writeRegister(reg::update, 0, timeout_ms);
}

Status Aw21009::readRegister(
    std::uint8_t address, std::uint8_t &value, std::uint32_t timeout_ms) const
{
    std::uint8_t result{};
    const Status status = device_.writeRead(&address, 1, &result, 1, timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Aw21009::writeRegister(
    std::uint8_t address, std::uint8_t value, std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Aw21009::updateBits(
    std::uint8_t address, std::uint8_t mask, std::uint8_t value, std::uint32_t timeout_ms)
{
    std::uint8_t previous{};
    const Status status = readRegister(address, previous, timeout_ms);
    if (isError(status))
        return status;
    const auto updated = static_cast<std::uint8_t>((previous & ~mask) | (value & mask));
    return updated == previous ? Status::ok : writeRegister(address, updated, timeout_ms);
}
}
