#include <pdl/drivers/power/sgm38121/sgm38121.hpp>

#include <pdl/core/log.hpp>

#include "sgm38121_registers.hpp"

namespace
{
namespace reg = pdl::power::sgm38121_registers;

bool isValidChannel(pdl::power::Sgm38121Channel channel) noexcept
{
    using pdl::power::Sgm38121Channel;
    switch (channel)
    {
    case Sgm38121Channel::dvdd1:
    case Sgm38121Channel::dvdd2:
    case Sgm38121Channel::avdd1:
    case Sgm38121Channel::avdd2:
        return true;
    }
    return false;
}

bool isDigitalChannel(pdl::power::Sgm38121Channel channel) noexcept
{
    return channel == pdl::power::Sgm38121Channel::dvdd1 ||
           channel == pdl::power::Sgm38121Channel::dvdd2;
}

bool isValidSlot(pdl::power::Sgm38121SequenceSlot slot) noexcept
{
    return static_cast<std::uint8_t>(slot) <=
           static_cast<std::uint8_t>(
               pdl::power::Sgm38121SequenceSlot::slot_7);
}

bool isValidSpeed(pdl::power::Sgm38121SequenceSpeed speed) noexcept
{
    using pdl::power::Sgm38121SequenceSpeed;
    switch (speed)
    {
    case Sgm38121SequenceSpeed::milliseconds_2:
    case Sgm38121SequenceSpeed::milliseconds_1:
    case Sgm38121SequenceSpeed::microseconds_500:
    case Sgm38121SequenceSpeed::microseconds_250:
        return true;
    }
    return false;
}

bool isValidSequenceState(pdl::power::Sgm38121SequenceState state) noexcept
{
    using pdl::power::Sgm38121SequenceState;
    switch (state)
    {
    case Sgm38121SequenceState::standby:
    case Sgm38121SequenceState::power_up:
    case Sgm38121SequenceState::shutdown:
        return true;
    }
    return false;
}

std::uint8_t channelBit(pdl::power::Sgm38121Channel channel) noexcept
{
    return static_cast<std::uint8_t>(
        1U << static_cast<std::uint8_t>(channel));
}

std::uint8_t voltageRegister(pdl::power::Sgm38121Channel channel) noexcept
{
    using pdl::power::Sgm38121Channel;
    switch (channel)
    {
    case Sgm38121Channel::dvdd1:
        return reg::dvdd1_voltage;
    case Sgm38121Channel::dvdd2:
        return reg::dvdd2_voltage;
    case Sgm38121Channel::avdd1:
        return reg::avdd1_voltage;
    case Sgm38121Channel::avdd2:
        return reg::avdd2_voltage;
    }
    return 0;
}
}

namespace pdl::power
{
Sgm38121::Sgm38121(I2cDevice &device) noexcept
    : device_(device)
{
}

Status Sgm38121::initialize()
{
    if (initialized_)
        return Status::already_initialized;

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("SGM38121 transport initialization failed: %s", statusName(status));
        return status;
    }
    initialized_ = true;

    std::uint8_t revision{};
    status = readChipRevision(revision);
    if (isError(status))
    {
        PDL_LOGE("SGM38121 revision read failed: %s", statusName(status));
        const Status cleanup_status = device_.deinitialize();
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "SGM38121 transport cleanup failed: %s",
                statusName(cleanup_status));
        }
        initialized_ = false;
        return status;
    }

    PDL_LOGI(
        "SGM38121 initialized: revision=0x%02X",
        static_cast<unsigned int>(revision));
    return Status::ok;
}

Status Sgm38121::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    const Status status = device_.deinitialize();
    if (isError(status))
    {
        PDL_LOGE("SGM38121 deinitialization failed: %s", statusName(status));
        return status;
    }

    initialized_ = false;
    PDL_LOGI("SGM38121 deinitialized");
    return Status::ok;
}

bool Sgm38121::isInitialized() const noexcept
{
    return initialized_;
}

Status Sgm38121::readChipRevision(
    std::uint8_t &revision,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegister(reg::chip_revision, value, timeout_ms);
    if (isOk(status))
        revision = value;
    return status;
}

Status Sgm38121::setChannelEnabled(
    Sgm38121Channel channel,
    bool enabled,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidChannel(channel))
        return Status::invalid_argument;

    const std::uint8_t bit = channelBit(channel);
    return updateRegisterBits(
        reg::enable,
        bit,
        enabled ? bit : 0U,
        timeout_ms);
}

Status Sgm38121::setAllChannelsEnabled(
    bool enabled,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : updateRegisterBits(
                     reg::enable,
                     reg::channel_mask,
                     enabled ? reg::channel_mask : 0U,
                     timeout_ms);
}

Status Sgm38121::readEnabledChannels(
    std::uint8_t &channel_mask,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegister(reg::enable, value, timeout_ms);
    if (isOk(status))
        channel_mask = static_cast<std::uint8_t>(value & reg::channel_mask);
    return status;
}

Status Sgm38121::setOutputVoltageMv(
    Sgm38121Channel channel,
    std::uint16_t millivolts,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidChannel(channel))
        return Status::invalid_argument;

    const bool digital = isDigitalChannel(channel);
    const std::uint16_t minimum = digital
                                      ? minimumDvddMillivolts
                                      : minimumAvddMillivolts;
    const std::uint16_t maximum = digital
                                      ? maximumDvddMillivolts
                                      : maximumAvddMillivolts;
    const std::uint16_t base = digital
                                   ? reg::dvdd_base_mv
                                   : reg::avdd_base_mv;
    if (millivolts < minimum || millivolts > maximum)
        return Status::invalid_argument;

    const std::uint8_t encoded = static_cast<std::uint8_t>(
        (millivolts - base) / voltageStepMillivolts);
    const Status status = writeRegister(
        voltageRegister(channel),
        encoded,
        timeout_ms);
    if (isOk(status))
    {
        PDL_LOGD(
            "SGM38121 channel %u voltage set to %u mV",
            static_cast<unsigned int>(channel),
            static_cast<unsigned int>(
                base + static_cast<std::uint16_t>(encoded) *
                           voltageStepMillivolts));
    }
    return status;
}

Status Sgm38121::readOutputVoltageMv(
    Sgm38121Channel channel,
    std::uint16_t &millivolts,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidChannel(channel))
        return Status::invalid_argument;

    std::uint8_t encoded{};
    const Status status = readRegister(
        voltageRegister(channel),
        encoded,
        timeout_ms);
    if (isError(status))
        return status;

    const bool digital = isDigitalChannel(channel);
    const std::uint8_t register_minimum = digital
                                              ? reg::dvdd_register_minimum
                                              : reg::avdd_register_minimum;
    const std::uint8_t register_maximum = digital
                                              ? reg::dvdd_register_maximum
                                              : reg::avdd_register_maximum;
    if (encoded < register_minimum || encoded > register_maximum)
        return Status::invalid_data;

    const std::uint16_t base = digital
                                   ? reg::dvdd_base_mv
                                   : reg::avdd_base_mv;
    millivolts = static_cast<std::uint16_t>(
        base + static_cast<std::uint16_t>(encoded) * voltageStepMillivolts);
    return Status::ok;
}

Status Sgm38121::setSequenceSlot(
    Sgm38121Channel channel,
    Sgm38121SequenceSlot slot,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidChannel(channel) || !isValidSlot(slot))
        return Status::invalid_argument;

    const bool second_channel =
        channel == Sgm38121Channel::dvdd2 ||
        channel == Sgm38121Channel::avdd2;
    const std::uint8_t shift = second_channel ? 4U : 0U;
    const std::uint8_t mask = static_cast<std::uint8_t>(
        reg::sequence_slot_mask << shift);
    const std::uint8_t value = static_cast<std::uint8_t>(
        static_cast<std::uint8_t>(slot) << shift);
    const std::uint8_t address = isDigitalChannel(channel)
                                     ? reg::dvdd_sequence
                                     : reg::avdd_sequence;
    return updateRegisterBits(address, mask, value, timeout_ms);
}

Status Sgm38121::setSequenceSpeed(
    Sgm38121SequenceSpeed speed,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidSpeed(speed))
        return Status::invalid_argument;

    return updateRegisterBits(
        reg::sequence_control,
        reg::sequence_speed_mask,
        static_cast<std::uint8_t>(speed),
        timeout_ms);
}

Status Sgm38121::setSequenceState(
    Sgm38121SequenceState state,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidSequenceState(state))
        return Status::invalid_argument;

    const Status status = updateRegisterBits(
        reg::sequence_control,
        reg::sequence_state_mask,
        static_cast<std::uint8_t>(state),
        timeout_ms);
    if (isOk(status))
    {
        PDL_LOGI(
            "SGM38121 sequence state set to %u",
            static_cast<unsigned int>(state));
    }
    return status;
}

Status Sgm38121::powerUpSequence(std::uint32_t timeout_ms) const
{
    return setSequenceState(Sgm38121SequenceState::power_up, timeout_ms);
}

Status Sgm38121::shutdownSequence(std::uint32_t timeout_ms) const
{
    return setSequenceState(Sgm38121SequenceState::shutdown, timeout_ms);
}

Status Sgm38121::enterStandby(std::uint32_t timeout_ms) const
{
    return setSequenceState(Sgm38121SequenceState::standby, timeout_ms);
}

Status Sgm38121::setManualDischargeEnabled(
    bool enabled,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : updateRegisterBits(
                     reg::discharge,
                     reg::manual_discharge,
                     enabled ? reg::manual_discharge : 0U,
                     timeout_ms);
}

Status Sgm38121::setChannelDischargeEnabled(
    Sgm38121Channel channel,
    bool enabled,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidChannel(channel))
        return Status::invalid_argument;

    const std::uint8_t bit = channelBit(channel);
    return updateRegisterBits(
        reg::discharge,
        bit,
        enabled ? bit : 0U,
        timeout_ms);
}

Status Sgm38121::setWakeupEnabled(
    bool enabled,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : updateRegisterBits(
                     reg::function,
                     reg::wakeup_enable,
                     enabled ? reg::wakeup_enable : 0U,
                     timeout_ms);
}

Status Sgm38121::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status Sgm38121::readRegister(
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

Status Sgm38121::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Sgm38121::updateRegisterBits(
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
