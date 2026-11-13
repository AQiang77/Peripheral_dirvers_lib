/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <pdl/drivers/audio/es7210/es7210.hpp>

#include <cstddef>
#include <limits>

#include <pdl/core/log.hpp>

#include "es7210_registers.hpp"

namespace
{
namespace reg = pdl::audio::es7210_registers;

constexpr std::uint8_t valid_microphone_mask = 0x0F;

struct ClockCoefficient
{
    std::uint32_t mclk_hz;
    std::uint32_t sample_rate_hz;
    std::uint8_t adc_divider;
    std::uint8_t dll_bypass;
    std::uint8_t doubler_enabled;
    std::uint8_t oversampling_ratio;
    std::uint8_t lrck_divider_high;
    std::uint8_t lrck_divider_low;
};

constexpr ClockCoefficient clock_coefficients[]{
    {12288000, 8000, 0x03, 0x01, 0x00, 0x20, 0x06, 0x00},
    {16384000, 8000, 0x04, 0x01, 0x00, 0x20, 0x08, 0x00},
    {19200000, 8000, 0x1E, 0x00, 0x01, 0x28, 0x09, 0x60},
    {4096000, 8000, 0x01, 0x01, 0x00, 0x20, 0x02, 0x00},
    {11289600, 11025, 0x02, 0x01, 0x00, 0x20, 0x01, 0x00},
    {12288000, 12000, 0x02, 0x01, 0x00, 0x20, 0x04, 0x00},
    {19200000, 12000, 0x14, 0x00, 0x01, 0x28, 0x06, 0x40},
    {4096000, 16000, 0x01, 0x01, 0x01, 0x20, 0x01, 0x00},
    {19200000, 16000, 0x0A, 0x00, 0x00, 0x1E, 0x04, 0x80},
    {16384000, 16000, 0x02, 0x01, 0x00, 0x20, 0x04, 0x00},
    {12288000, 16000, 0x03, 0x01, 0x01, 0x20, 0x03, 0x00},
    {11289600, 22050, 0x01, 0x01, 0x00, 0x20, 0x02, 0x00},
    {12288000, 24000, 0x01, 0x01, 0x00, 0x20, 0x02, 0x00},
    {19200000, 24000, 0x0A, 0x00, 0x01, 0x28, 0x03, 0x20},
    {8192000, 32000, 0x01, 0x01, 0x01, 0x20, 0x01, 0x00},
    {12288000, 32000, 0x03, 0x00, 0x00, 0x20, 0x01, 0x80},
    {16384000, 32000, 0x01, 0x01, 0x00, 0x20, 0x02, 0x00},
    {19200000, 32000, 0x05, 0x00, 0x00, 0x1E, 0x02, 0x58},
    {11289600, 44100, 0x01, 0x01, 0x01, 0x20, 0x01, 0x00},
    {12288000, 48000, 0x01, 0x01, 0x01, 0x20, 0x01, 0x00},
    {19200000, 48000, 0x05, 0x00, 0x01, 0x28, 0x01, 0x90},
    {16384000, 64000, 0x01, 0x01, 0x00, 0x20, 0x01, 0x00},
    {19200000, 64000, 0x05, 0x00, 0x01, 0x1E, 0x01, 0x2C},
    {11289600, 88200, 0x01, 0x01, 0x01, 0x20, 0x00, 0x80},
    {12288000, 96000, 0x01, 0x01, 0x01, 0x20, 0x00, 0x80},
    {19200000, 96000, 0x05, 0x00, 0x01, 0x28, 0x00, 0xC8},
};

std::uint8_t microphoneMask(pdl::audio::Es7210Microphone microphones) noexcept
{
    return static_cast<std::uint8_t>(microphones);
}

bool isValidMicrophones(pdl::audio::Es7210Microphone microphones) noexcept
{
    const std::uint8_t mask = microphoneMask(microphones);
    return mask != 0 && (mask & static_cast<std::uint8_t>(~valid_microphone_mask)) == 0;
}

bool isValidGain(pdl::audio::Es7210MicrophoneGain gain) noexcept
{
    return static_cast<std::uint8_t>(gain) <=
           static_cast<std::uint8_t>(pdl::audio::Es7210MicrophoneGain::db37_5);
}

bool isValidMclkSource(pdl::audio::Es7210MclkSource source) noexcept
{
    using pdl::audio::Es7210MclkSource;
    return source == Es7210MclkSource::pad ||
           source == Es7210MclkSource::clock_doubler;
}

bool isValidWordLength(pdl::audio::Es7210WordLength word_length) noexcept
{
    using pdl::audio::Es7210WordLength;
    return word_length == Es7210WordLength::bits16 ||
           word_length == Es7210WordLength::bits24 ||
           word_length == Es7210WordLength::bits32;
}

bool isValidSerialFormat(pdl::audio::Es7210SerialFormat format) noexcept
{
    using pdl::audio::Es7210SerialFormat;
    return format == Es7210SerialFormat::i2s ||
           format == Es7210SerialFormat::left_justified ||
           format == Es7210SerialFormat::dsp_a ||
           format == Es7210SerialFormat::dsp_b;
}

std::uint8_t microphoneCount(pdl::audio::Es7210Microphone microphones) noexcept
{
    std::uint8_t count{};
    std::uint8_t mask = microphoneMask(microphones);
    while (mask != 0)
    {
        count = static_cast<std::uint8_t>(count + (mask & 1U));
        mask = static_cast<std::uint8_t>(mask >> 1U);
    }
    return count;
}

const ClockCoefficient *findClockCoefficient(
    std::uint32_t mclk_hz,
    std::uint32_t sample_rate_hz) noexcept
{
    for (const ClockCoefficient &coefficient : clock_coefficients)
    {
        if (coefficient.mclk_hz == mclk_hz &&
            coefficient.sample_rate_hz == sample_rate_hz)
        {
            return &coefficient;
        }
    }
    return nullptr;
}
}

namespace pdl::audio
{
Es7210::Es7210(I2cDevice &device) noexcept
    : device_(device)
{
}

Status Es7210::initialize(const Es7210Config &config, std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0 || !isValidMicrophones(config.microphones) ||
        !isValidMclkSource(config.mclk_source) || config.mclk_divider == 0 ||
        !isValidGain(config.microphone_gain))
    {
        return Status::invalid_argument;
    }

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize ES7210 transport: %s", statusName(status));
        return status;
    }

    config_ = config;
    for (Es7210MicrophoneGain &gain : microphone_gains_)
        gain = config.microphone_gain;

    const auto fail = [this](Status failure) {
        const Status cleanup_status = device_.deinitialize();
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "Failed to clean up ES7210 transport: %s",
                statusName(cleanup_status));
        }
        config_ = {};
        active_clock_register_ = 0;
        enabled_ = false;
        return failure;
    };

    constexpr RegisterValue initial_sequence[]{
        {reg::reset, 0xFF},
        {reg::reset, 0x41},
        {reg::clock_off, 0x3F},
        {reg::time_control_0, 0x30},
        {reg::time_control_1, 0x30},
        {reg::adc12_hpf_2, 0x2A},
        {reg::adc12_hpf_1, 0x0A},
        {reg::adc34_hpf_2, 0x0A},
        {reg::adc34_hpf_1, 0x2A},
    };
    status = writeSequenceRaw(
        initial_sequence,
        static_cast<std::uint32_t>(sizeof(initial_sequence) / sizeof(initial_sequence[0])),
        timeout_ms);

    if (isOk(status))
    {
        status = updateRegisterBitsRaw(
            reg::mode_config,
            reg::master_mode_mask,
            config.master_mode ? reg::master_mode_mask : 0,
            timeout_ms);
    }
    if (isOk(status) && config.master_mode)
    {
        status = updateRegisterBitsRaw(
            reg::master_clock,
            reg::mclk_source_mask,
            config.mclk_source == Es7210MclkSource::clock_doubler
                ? reg::mclk_source_mask
                : 0,
            timeout_ms);
    }

    constexpr RegisterValue analog_sequence[]{
        {reg::analog, 0x43},
        {reg::mic12_bias, 0x70},
        {reg::mic34_bias, 0x70},
        {reg::oversampling_ratio, 0x20},
        {reg::main_clock, 0xC1},
    };
    if (isOk(status))
    {
        status = writeSequenceRaw(
            analog_sequence,
            static_cast<std::uint32_t>(sizeof(analog_sequence) / sizeof(analog_sequence[0])),
            timeout_ms);
    }
    if (isOk(status))
        status = configureMicrophonesRaw(config.microphones, timeout_ms);

    std::uint8_t active_clock{};
    if (isOk(status))
        status = readRegisterRaw(reg::clock_off, active_clock, timeout_ms);
    if (isOk(status))
        active_clock_register_ = active_clock;
    if (isOk(status))
    {
        status = config.enable_after_initialization
                     ? startRaw(timeout_ms)
                     : stopRaw(timeout_ms);
    }
    if (isError(status))
    {
        PDL_LOGE("ES7210 initialization failed: %s", statusName(status));
        return fail(status);
    }

    initialized_ = true;
    enabled_ = config.enable_after_initialization;
    PDL_LOGI(
        "ES7210 initialized in %s mode with microphone mask 0x%02X",
        config.master_mode ? "master" : "slave",
        static_cast<unsigned int>(microphoneMask(config.microphones)));
    return Status::ok;
}

Status Es7210::deinitialize(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    const Status stop_status = enabled_ ? stopRaw(timeout_ms) : Status::ok;
    const Status transport_status = device_.deinitialize();
    if (isError(transport_status))
    {
        PDL_LOGE("Failed to deinitialize ES7210 transport: %s", statusName(transport_status));
        return transport_status;
    }

    initialized_ = false;
    enabled_ = false;
    active_clock_register_ = 0;
    config_ = {};
    PDL_LOGI("ES7210 deinitialized");
    return stop_status;
}

bool Es7210::isInitialized() const noexcept
{
    return initialized_;
}

Status Es7210::configureSample(
    const Es7210SampleConfig &config,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (config.sample_rate_hz == 0 || !isValidWordLength(config.word_length) ||
        !isValidSerialFormat(config.format))
    {
        return Status::invalid_argument;
    }

    if (config_.master_mode)
    {
        const std::uint64_t mclk_hz =
            static_cast<std::uint64_t>(config.sample_rate_hz) * config_.mclk_divider;
        if (mclk_hz > std::numeric_limits<std::uint32_t>::max() ||
            findClockCoefficient(
                static_cast<std::uint32_t>(mclk_hz),
                config.sample_rate_hz) == nullptr)
        {
            return Status::unsupported;
        }
    }

    Status status = configureWordLengthRaw(config.word_length, timeout_ms);
    if (isOk(status))
        status = configureClockRaw(config.sample_rate_hz, timeout_ms);
    if (isOk(status))
        status = configureSerialFormatRaw(config.format, timeout_ms);
    if (isOk(status))
    {
        PDL_LOGI(
            "ES7210 sample format configured: %lu Hz, %u-bit",
            static_cast<unsigned long>(config.sample_rate_hz),
            static_cast<unsigned int>(config.word_length));
    }
    return status;
}

Status Es7210::setEnabled(bool enabled, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (enabled == enabled_)
        return Status::ok;

    const Status status = enabled ? startRaw(timeout_ms) : stopRaw(timeout_ms);
    if (isOk(status))
    {
        enabled_ = enabled;
        PDL_LOGI("ES7210 %s", enabled ? "enabled" : "disabled");
    }
    return status;
}

bool Es7210::isEnabled() const noexcept
{
    return enabled_;
}

Status Es7210::setMuted(bool muted, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    const std::uint8_t value = muted ? reg::mute_mask : 0;
    Status status = updateRegisterBitsRaw(
        reg::adc34_mute_range, reg::mute_mask, value, timeout_ms);
    if (isOk(status))
    {
        status = updateRegisterBitsRaw(
            reg::adc12_mute_range, reg::mute_mask, value, timeout_ms);
    }
    if (isOk(status))
        PDL_LOGI("ES7210 %s", muted ? "muted" : "unmuted");
    return status;
}

Status Es7210::readMuted(bool &muted, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t adc34{};
    Status status = readRegisterRaw(reg::adc34_mute_range, adc34, timeout_ms);
    std::uint8_t adc12{};
    if (isOk(status))
        status = readRegisterRaw(reg::adc12_mute_range, adc12, timeout_ms);
    if (isError(status))
        return status;

    muted = (adc34 & reg::mute_mask) == reg::mute_mask &&
            (adc12 & reg::mute_mask) == reg::mute_mask;
    return Status::ok;
}

Status Es7210::setMicrophoneGain(
    Es7210MicrophoneGain gain,
    Es7210Microphone microphones,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t requested = microphoneMask(microphones);
    const std::uint8_t configured = microphoneMask(config_.microphones);
    if (requested == 0)
        requested = configured;
    if (!isValidGain(gain) ||
        (requested & static_cast<std::uint8_t>(~configured)) != 0)
    {
        return Status::invalid_argument;
    }

    constexpr std::uint8_t gain_registers[]{
        reg::mic1_gain,
        reg::mic2_gain,
        reg::mic3_gain,
        reg::mic4_gain,
    };
    for (std::size_t index = 0; index < 4; ++index)
    {
        if ((requested & (1U << index)) == 0)
            continue;
        const Status status = updateRegisterBitsRaw(
            gain_registers[index],
            reg::microphone_gain_mask,
            static_cast<std::uint8_t>(gain),
            timeout_ms);
        if (isError(status))
            return status;
        microphone_gains_[index] = gain;
    }
    return Status::ok;
}

Status Es7210::readRegister(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    return readRegisterRaw(address, value, timeout_ms);
}

Status Es7210::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    return writeRegisterRaw(address, value, timeout_ms);
}

Status Es7210::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0)
        return Status::invalid_argument;
    return Status::ok;
}

Status Es7210::readRegisterRaw(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t result{};
    const Status status = device_.writeRead(
        &address, sizeof(address), &result, sizeof(result), timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Es7210::writeRegisterRaw(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Es7210::updateRegisterBitsRaw(
    std::uint8_t address,
    std::uint8_t mask,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t previous{};
    Status status = readRegisterRaw(address, previous, timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t updated = static_cast<std::uint8_t>(
        (previous & static_cast<std::uint8_t>(~mask)) | (value & mask));
    if (updated == previous)
        return Status::ok;
    return writeRegisterRaw(address, updated, timeout_ms);
}

Status Es7210::writeSequenceRaw(
    const RegisterValue *sequence,
    std::uint32_t count,
    std::uint32_t timeout_ms) const
{
    for (std::uint32_t index = 0; index < count; ++index)
    {
        const Status status = writeRegisterRaw(
            sequence[index].address, sequence[index].value, timeout_ms);
        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Es7210::configureMicrophonesRaw(
    Es7210Microphone microphones,
    std::uint32_t timeout_ms) const
{
    constexpr std::uint8_t gain_registers[]{
        reg::mic1_gain,
        reg::mic2_gain,
        reg::mic3_gain,
        reg::mic4_gain,
    };
    for (std::uint8_t gain_register : gain_registers)
    {
        const Status status = updateRegisterBitsRaw(
            gain_register, reg::microphone_enable_mask, 0, timeout_ms);
        if (isError(status))
            return status;
    }

    constexpr RegisterValue power_off_sequence[]{
        {reg::mic12_power, 0xFF},
        {reg::mic34_power, 0xFF},
    };
    Status status = writeSequenceRaw(
        power_off_sequence,
        static_cast<std::uint32_t>(sizeof(power_off_sequence) / sizeof(power_off_sequence[0])),
        timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t selected = microphoneMask(microphones);
    std::uint8_t clock_mask{};
    if ((selected & 0x03U) != 0)
    {
        clock_mask = static_cast<std::uint8_t>(clock_mask | 0x0BU);
        status = writeRegisterRaw(reg::mic12_power, 0x00, timeout_ms);
    }
    if (isOk(status) && (selected & 0x0CU) != 0)
    {
        clock_mask = static_cast<std::uint8_t>(clock_mask | 0x15U);
        status = writeRegisterRaw(reg::mic34_power, 0x00, timeout_ms);
    }
    if (isOk(status))
        status = updateRegisterBitsRaw(reg::clock_off, clock_mask, 0, timeout_ms);
    if (isError(status))
        return status;

    for (std::size_t index = 0; index < 4; ++index)
    {
        if ((selected & (1U << index)) == 0)
            continue;
        status = updateRegisterBitsRaw(
            gain_registers[index],
            static_cast<std::uint8_t>(
                reg::microphone_enable_mask | reg::microphone_gain_mask),
            static_cast<std::uint8_t>(
                reg::microphone_enable_mask |
                static_cast<std::uint8_t>(microphone_gains_[index])),
            timeout_ms);
        if (isError(status))
            return status;
    }

    const bool tdm_enabled = microphoneCount(microphones) >= 3;
    return writeRegisterRaw(
        reg::serial_interface_2, tdm_enabled ? 0x02 : 0x00, timeout_ms);
}

Status Es7210::configureClockRaw(
    std::uint32_t sample_rate_hz,
    std::uint32_t timeout_ms) const
{
    if (!config_.master_mode)
        return Status::ok;

    const std::uint64_t mclk_hz =
        static_cast<std::uint64_t>(sample_rate_hz) * config_.mclk_divider;
    if (mclk_hz > std::numeric_limits<std::uint32_t>::max())
        return Status::unsupported;
    const ClockCoefficient *coefficient = findClockCoefficient(
        static_cast<std::uint32_t>(mclk_hz), sample_rate_hz);
    if (coefficient == nullptr)
        return Status::unsupported;

    const std::uint8_t main_clock_value = static_cast<std::uint8_t>(
        coefficient->adc_divider |
        (coefficient->doubler_enabled << 6U) |
        (coefficient->dll_bypass << 7U));
    const RegisterValue sequence[]{
        {reg::main_clock, main_clock_value},
        {reg::oversampling_ratio, coefficient->oversampling_ratio},
        {reg::lrck_divider_high, coefficient->lrck_divider_high},
        {reg::lrck_divider_low, coefficient->lrck_divider_low},
    };
    return writeSequenceRaw(
        sequence,
        static_cast<std::uint32_t>(sizeof(sequence) / sizeof(sequence[0])),
        timeout_ms);
}

Status Es7210::configureWordLengthRaw(
    Es7210WordLength word_length,
    std::uint32_t timeout_ms) const
{
    std::uint8_t value{};
    switch (word_length)
    {
    case Es7210WordLength::bits16:
        value = 0x60;
        break;
    case Es7210WordLength::bits24:
        value = 0x00;
        break;
    case Es7210WordLength::bits32:
        value = 0x80;
        break;
    default:
        return Status::invalid_argument;
    }
    return updateRegisterBitsRaw(
        reg::serial_interface_1, reg::word_length_mask, value, timeout_ms);
}

Status Es7210::configureSerialFormatRaw(
    Es7210SerialFormat format,
    std::uint32_t timeout_ms) const
{
    std::uint8_t value{};
    switch (format)
    {
    case Es7210SerialFormat::i2s:
        value = 0x00;
        break;
    case Es7210SerialFormat::left_justified:
        value = 0x01;
        break;
    case Es7210SerialFormat::dsp_a:
        value = 0x13;
        break;
    case Es7210SerialFormat::dsp_b:
        value = 0x03;
        break;
    default:
        return Status::invalid_argument;
    }
    return updateRegisterBitsRaw(
        reg::serial_interface_1, reg::serial_format_mask, value, timeout_ms);
}

Status Es7210::startRaw(std::uint32_t timeout_ms) const
{
    const RegisterValue sequence[]{
        {reg::clock_off, active_clock_register_},
        {reg::power_down, 0x00},
        {reg::analog, 0x43},
        {reg::mic1_power, 0x08},
        {reg::mic2_power, 0x08},
        {reg::mic3_power, 0x08},
        {reg::mic4_power, 0x08},
    };
    Status status = writeSequenceRaw(
        sequence,
        static_cast<std::uint32_t>(sizeof(sequence) / sizeof(sequence[0])),
        timeout_ms);
    if (isOk(status))
        status = configureMicrophonesRaw(config_.microphones, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::analog, 0x43, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::reset, 0x71, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::reset, 0x41, timeout_ms);
    return status;
}

Status Es7210::stopRaw(std::uint32_t timeout_ms) const
{
    constexpr RegisterValue sequence[]{
        {reg::mic1_power, 0xFF},
        {reg::mic2_power, 0xFF},
        {reg::mic3_power, 0xFF},
        {reg::mic4_power, 0xFF},
        {reg::mic12_power, 0xFF},
        {reg::mic34_power, 0xFF},
        {reg::analog, 0xC0},
        {reg::clock_off, 0x7F},
        {reg::power_down, 0x07},
    };
    return writeSequenceRaw(
        sequence,
        static_cast<std::uint32_t>(sizeof(sequence) / sizeof(sequence[0])),
        timeout_ms);
}
}
