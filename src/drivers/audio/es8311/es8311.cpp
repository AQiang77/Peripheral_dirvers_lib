/*
 * SPDX-FileCopyrightText: 2026 OpenAI
 * SPDX-License-Identifier: Apache-2.0
 *
 * The clock coefficient table is derived from Espressif's ES8311 reference
 * implementation (MIT license, Copyright 2019 Espressif Systems).
 */

#include <pdl/drivers/audio/es8311/es8311.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include <pdl/core/log.hpp>

#include "es8311_registers.hpp"

namespace
{
namespace reg = pdl::audio::es8311_registers;

struct ClockCoefficient
{
    std::uint32_t mclk_hz;
    std::uint32_t sample_rate_hz;
    std::uint8_t pre_divider;
    std::uint8_t pre_multiplier;
    std::uint8_t adc_divider;
    std::uint8_t dac_divider;
    std::uint8_t double_speed;
    std::uint8_t lrck_high;
    std::uint8_t lrck_low;
    std::uint8_t bclk_divider;
    std::uint8_t adc_osr;
    std::uint8_t dac_osr;
};

// Coefficients copied from the supplied Espressif ES8311 reference header.
constexpr ClockCoefficient kClockCoefficients[]{
    {12288000, 8000, 0x06, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {18432000, 8000, 0x03, 0x02, 0x03, 0x03, 0x00, 0x05, 0xff, 0x18, 0x10, 0x10},
    {16384000, 8000, 0x08, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {8192000, 8000, 0x04, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 8000, 0x03, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {4096000, 8000, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 8000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {2048000, 8000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 8000, 0x03, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1024000, 8000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {11289600, 11025, 0x04, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {5644800, 11025, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {2822400, 11025, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1411200, 11025, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {12288000, 12000, 0x04, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 12000, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 12000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 12000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {12288000, 16000, 0x03, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {18432000, 16000, 0x03, 0x02, 0x03, 0x03, 0x00, 0x02, 0xff, 0x0c, 0x10, 0x10},
    {16384000, 16000, 0x04, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {8192000, 16000, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 16000, 0x03, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {4096000, 16000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 16000, 0x03, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {2048000, 16000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 16000, 0x03, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1024000, 16000, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {11289600, 22050, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {5644800, 22050, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {2822400, 22050, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1411200, 22050, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {12288000, 24000, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {18432000, 24000, 0x03, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 24000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 24000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 24000, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {12288000, 32000, 0x03, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {18432000, 32000, 0x03, 0x04, 0x03, 0x03, 0x00, 0x02, 0xff, 0x0c, 0x10, 0x10},
    {16384000, 32000, 0x02, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {8192000, 32000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 32000, 0x03, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {4096000, 32000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 32000, 0x03, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {2048000, 32000, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 32000, 0x03, 0x08, 0x01, 0x01, 0x01, 0x00, 0x7f, 0x02, 0x10, 0x10},
    {1024000, 32000, 0x01, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {11289600, 44100, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {5644800, 44100, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {2822400, 44100, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1411200, 44100, 0x01, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {12288000, 48000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {18432000, 48000, 0x03, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 48000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 48000, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 48000, 0x01, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {12288000, 64000, 0x03, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {18432000, 64000, 0x03, 0x04, 0x03, 0x03, 0x01, 0x01, 0x7f, 0x06, 0x10, 0x10},
    {16384000, 64000, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {8192000, 64000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 64000, 0x01, 0x04, 0x03, 0x03, 0x01, 0x01, 0x7f, 0x06, 0x10, 0x10},
    {4096000, 64000, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 64000, 0x01, 0x08, 0x03, 0x03, 0x01, 0x01, 0x7f, 0x06, 0x10, 0x10},
    {2048000, 64000, 0x01, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 64000, 0x01, 0x08, 0x01, 0x01, 0x01, 0x00, 0xbf, 0x03, 0x18, 0x18},
    {1024000, 64000, 0x01, 0x08, 0x01, 0x01, 0x01, 0x00, 0x7f, 0x02, 0x10, 0x10},
    {11289600, 88200, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {5644800, 88200, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {2822400, 88200, 0x01, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1411200, 88200, 0x01, 0x08, 0x01, 0x01, 0x01, 0x00, 0x7f, 0x02, 0x10, 0x10},
    {12288000, 96000, 0x01, 0x02, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {18432000, 96000, 0x03, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {6144000, 96000, 0x01, 0x04, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {3072000, 96000, 0x01, 0x08, 0x01, 0x01, 0x00, 0x00, 0xff, 0x04, 0x10, 0x10},
    {1536000, 96000, 0x01, 0x08, 0x01, 0x01, 0x01, 0x00, 0x7f, 0x02, 0x10, 0x10},
};

const ClockCoefficient *findClockCoefficient(
    std::uint32_t mclk_hz,
    std::uint32_t sample_rate_hz) noexcept
{
    for (const ClockCoefficient &candidate : kClockCoefficients)
    {
        if (candidate.mclk_hz == mclk_hz &&
            candidate.sample_rate_hz == sample_rate_hz)
        {
            return &candidate;
        }
    }
    return nullptr;
}

bool isValidClockSource(pdl::audio::Es8311ClockSource source) noexcept
{
    using pdl::audio::Es8311ClockSource;
    return source == Es8311ClockSource::mclk_pin ||
           source == Es8311ClockSource::sclk_pin;
}

bool isValidFormat(pdl::audio::Es8311SerialFormat format) noexcept
{
    using pdl::audio::Es8311SerialFormat;
    return format == Es8311SerialFormat::i2s ||
           format == Es8311SerialFormat::left_justified ||
           format == Es8311SerialFormat::dsp_a;
}

bool isValidWordLength(pdl::audio::Es8311WordLength word_length) noexcept
{
    using pdl::audio::Es8311WordLength;
    return word_length == Es8311WordLength::bits16 ||
           word_length == Es8311WordLength::bits24 ||
           word_length == Es8311WordLength::bits32;
}

bool isValidMode(pdl::audio::Es8311Mode mode) noexcept
{
    using pdl::audio::Es8311Mode;
    return mode == Es8311Mode::encode || mode == Es8311Mode::decode ||
           mode == Es8311Mode::both;
}

bool isValidGain(pdl::audio::Es8311MicrophoneGain gain) noexcept
{
    return static_cast<std::uint8_t>(gain) <=
           static_cast<std::uint8_t>(pdl::audio::Es8311MicrophoneGain::db42);
}

std::uint8_t preMultiplierCode(std::uint8_t multiplier) noexcept
{
    switch (multiplier)
    {
    case 1: return 0;
    case 2: return 1;
    case 4: return 2;
    case 8: return 3;
    default: return 0;
    }
}

std::uint8_t volumeRegister(std::uint8_t percent) noexcept
{
    if (percent == 0)
        return 0;
    const double normalized = static_cast<double>(percent) / 100.0;
    return static_cast<std::uint8_t>(std::lround(
        255.0 * std::log10(9.0 * normalized + 1.0)));
}

std::uint8_t volumePercent(std::uint8_t value) noexcept
{
    if (value == 0)
        return 0;
    const double normalized = static_cast<double>(value) / 255.0;
    const double percent =
        (std::pow(10.0, normalized) - 1.0) / 9.0 * 100.0;
    const auto rounded = static_cast<int>(std::lround(percent));
    return static_cast<std::uint8_t>(rounded > 100 ? 100 : rounded);
}
}

namespace pdl::audio
{
Es8311::Es8311(I2cDevice &device) noexcept
    : device_(device)
{
}

Status Es8311::initialize(
    const Es8311Config &config,
    std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0 || config.mclk_divider == 0 ||
        !isValidClockSource(config.clock_source))
    {
        return Status::invalid_argument;
    }

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize ES8311 transport: %s", statusName(status));
        return status;
    }

    config_ = config;
    initialized_ = true;
    enabled_ = false;
    muted_ = false;
    volume_known_ = false;

    const auto fail = [this](Status failure) {
        const Status cleanup = device_.deinitialize();
        if (isError(cleanup))
        {
            PDL_LOGE("Failed to clean up ES8311 transport: %s", statusName(cleanup));
        }
        config_ = {};
        volume_register_ = 0;
        volume_known_ = false;
        initialized_ = false;
        enabled_ = false;
        muted_ = false;
        mode_ = Es8311Mode::both;
        return failure;
    };

    constexpr RegisterValue initialization_sequence[]{
        {reg::clock_manager_1, 0x30},
        {reg::clock_manager_2, 0x00},
        {reg::clock_manager_3, 0x10},
        {reg::adc_gain, 0x24},
        {reg::clock_manager_4, 0x10},
        {reg::clock_manager_5, 0x00},
        {reg::system_0b, 0x00},
        {reg::system_0c, 0x00},
        {reg::system_10, 0x1F},
        {reg::system_11, 0x7F},
        {reg::reset, 0x80},
    };
    status = writeSequence(
        initialization_sequence,
        static_cast<std::uint32_t>(sizeof(initialization_sequence) /
                                   sizeof(initialization_sequence[0])),
        timeout_ms);
    if (isError(status))
        return fail(status);

    status = updateRegisterBits(
        reg::reset,
        reg::master_mode_mask,
        config.master_mode ? reg::master_mode_mask : 0,
        timeout_ms);
    if (isOk(status))
    {
        status = writeRegisterRaw(reg::clock_manager_1, 0x3F, timeout_ms);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::clock_manager_1,
            reg::clock_source_sclk_mask,
            config.clock_source == Es8311ClockSource::sclk_pin
                ? reg::clock_source_sclk_mask
                : 0,
            timeout_ms);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::clock_manager_1,
            reg::mclk_invert_mask,
            config.invert_mclk ? reg::mclk_invert_mask : 0,
            timeout_ms);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::clock_manager_6,
            reg::sclk_invert_mask,
            config.invert_sclk ? reg::sclk_invert_mask : 0,
            timeout_ms);
    }
    if (isOk(status))
    {
        status = writeRegisterRaw(reg::system_13, 0x10, timeout_ms);
    }
    if (isOk(status))
        status = writeRegisterRaw(reg::adc_1b, 0x0A, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::adc_1c, 0x6A, timeout_ms);
    if (isError(status))
    {
        PDL_LOGE("ES8311 initialization failed: %s", statusName(status));
        return fail(status);
    }

    std::uint8_t volume{};
    if (isOk(readRegisterRaw(reg::dac_volume, volume, timeout_ms)))
    {
        volume_register_ = volume;
        volume_known_ = true;
    }

    if (config.enable_after_initialization)
    {
        status = startRaw(Es8311Mode::both, timeout_ms);
        if (isError(status))
        {
            PDL_LOGE("ES8311 enable after initialization failed: %s", statusName(status));
            return fail(status);
        }
        enabled_ = true;
        mode_ = Es8311Mode::both;
    }

    PDL_LOGI(
        "ES8311 initialized in %s mode using %s",
        config.master_mode ? "master" : "slave",
        config.clock_source == Es8311ClockSource::mclk_pin ? "MCLK" : "SCLK-derived clock");
    return Status::ok;
}

Status Es8311::deinitialize(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    Status first_error = Status::ok;
    if (enabled_)
        first_error = suspend(timeout_ms);

    const Status transport = device_.deinitialize();
    if (isError(transport))
    {
        PDL_LOGE("Failed to deinitialize ES8311 transport: %s", statusName(transport));
        return transport;
    }

    config_ = {};
    volume_register_ = 0;
    volume_known_ = false;
    initialized_ = false;
    enabled_ = false;
    muted_ = false;
    mode_ = Es8311Mode::both;
    PDL_LOGI("ES8311 deinitialized");
    return first_error;
}

bool Es8311::isInitialized() const noexcept
{
    return initialized_;
}

Status Es8311::configureSample(
    const Es8311SampleConfig &config,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (config.sample_rate_hz == 0 || !isValidWordLength(config.word_length) ||
        !isValidFormat(config.format))
    {
        return Status::invalid_argument;
    }

    std::uint32_t mclk_hz = config.mclk_frequency_hz;
    if (mclk_hz == 0)
    {
        const std::uint64_t derived =
            static_cast<std::uint64_t>(config.sample_rate_hz) * config_.mclk_divider;
        if (derived > std::numeric_limits<std::uint32_t>::max())
            return Status::invalid_argument;
        mclk_hz = static_cast<std::uint32_t>(derived);
    }

    Status status = configureClock(config.sample_rate_hz, mclk_hz, timeout_ms);
    if (isOk(status))
        status = configureWordLength(config.word_length, timeout_ms);
    if (isOk(status))
        status = configureSerialFormat(config.format, timeout_ms);
    if (isOk(status))
    {
        PDL_LOGI(
            "ES8311 sample format configured: %lu Hz, %u-bit",
            static_cast<unsigned long>(config.sample_rate_hz),
            static_cast<unsigned int>(config.word_length));
    }
    return status;
}

Status Es8311::setEnabled(
    bool enabled,
    Es8311Mode mode,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidMode(mode))
        return Status::invalid_argument;
    if (enabled == enabled_ && (!enabled || mode == mode_))
        return Status::ok;

    Status status = enabled ? startRaw(mode, timeout_ms) : suspend(timeout_ms);
    if (isOk(status))
    {
        enabled_ = enabled;
        if (enabled)
            mode_ = mode;
        PDL_LOGI("ES8311 %s", enabled ? "enabled" : "disabled");
    }
    return status;
}

bool Es8311::isEnabled() const noexcept
{
    return initialized_ && enabled_;
}

Status Es8311::setMuted(bool muted, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (muted == muted_)
        return Status::ok;

    const Status status = setMutedRaw(muted, timeout_ms);
    if (isOk(status))
    {
        muted_ = muted;
        PDL_LOGI("ES8311 %s", muted ? "muted" : "unmuted");
    }
    return status;
}

Status Es8311::readMuted(bool &muted, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegisterRaw(reg::dac_31, value, timeout_ms);
    if (isOk(status))
        muted = (value & 0x20U) != 0;
    return status;
}

Status Es8311::setVolumePercent(
    std::uint8_t percent,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (percent > 100U)
        return Status::invalid_argument;

    const std::uint8_t value = volumeRegister(percent);
    const Status status = writeRegisterRaw(reg::dac_volume, value, timeout_ms);
    if (isOk(status))
    {
        volume_register_ = value;
        volume_known_ = true;
    }
    return status;
}

Status Es8311::readVolumePercent(
    std::uint8_t &percent,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegisterRaw(reg::dac_volume, value, timeout_ms);
    if (isOk(status))
        percent = volumePercent(value);
    return status;
}

Status Es8311::setMicrophoneGain(
    Es8311MicrophoneGain gain,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidGain(gain))
        return Status::invalid_argument;

    // The supplied reference writes the complete gain register value. Keep this
    // operation explicit because the reference does not document a safe mask.
    return writeRegisterRaw(
        reg::adc_gain,
        static_cast<std::uint8_t>(gain),
        timeout_ms);
}

Status Es8311::readRegister(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready) ? ready : readRegisterRaw(address, value, timeout_ms);
}

Status Es8311::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready) ? ready : writeRegisterRaw(address, value, timeout_ms);
}

Status Es8311::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0)
        return Status::invalid_argument;
    return Status::ok;
}

Status Es8311::readRegisterRaw(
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

Status Es8311::writeRegisterRaw(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Es8311::updateRegisterBits(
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
    return updated == previous
               ? Status::ok
               : writeRegisterRaw(address, updated, timeout_ms);
}

Status Es8311::writeSequence(
    const RegisterValue *sequence,
    std::uint32_t count,
    std::uint32_t timeout_ms) const
{
    if (sequence == nullptr || count == 0 || timeout_ms == 0)
        return Status::invalid_argument;

    for (std::uint32_t index = 0; index < count; ++index)
    {
        const Status status = writeRegisterRaw(
            sequence[index].address, sequence[index].value, timeout_ms);
        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Es8311::configureClock(
    std::uint32_t sample_rate_hz,
    std::uint32_t mclk_frequency_hz,
    std::uint32_t timeout_ms) const
{
    const ClockCoefficient *coefficient = findClockCoefficient(
        mclk_frequency_hz, sample_rate_hz);
    if (coefficient == nullptr)
    {
        PDL_LOGE(
            "Unsupported ES8311 clock: sample=%lu Hz, MCLK=%lu Hz",
            static_cast<unsigned long>(sample_rate_hz),
            static_cast<unsigned long>(mclk_frequency_hz));
        return Status::unsupported;
    }

    Status status = updateRegisterBits(
        reg::clock_manager_2,
        static_cast<std::uint8_t>(
            reg::clock_pre_divider_mask | reg::clock_pre_multiplier_mask),
        static_cast<std::uint8_t>(
            ((coefficient->pre_divider - 1U) << 5U) |
            (preMultiplierCode(coefficient->pre_multiplier) << 3U)),
        timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t divider_value = static_cast<std::uint8_t>(
        ((coefficient->adc_divider - 1U) << 4U) |
        (coefficient->dac_divider - 1U));
    status = writeRegisterRaw(reg::clock_manager_5, divider_value, timeout_ms);
    if (isError(status))
        return status;

    status = updateRegisterBits(
        reg::clock_manager_3,
        0x7FU,
        static_cast<std::uint8_t>(
            (coefficient->double_speed << 6U) | coefficient->adc_osr),
        timeout_ms);
    if (isError(status))
        return status;
    status = updateRegisterBits(
        reg::clock_manager_4,
        0x7FU,
        coefficient->dac_osr,
        timeout_ms);
    if (isError(status))
        return status;
    status = updateRegisterBits(
        reg::clock_manager_7,
        reg::lrck_high_mask,
        coefficient->lrck_high,
        timeout_ms);
    if (isError(status))
        return status;
    status = writeRegisterRaw(reg::clock_manager_8, coefficient->lrck_low, timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t bclk_value = static_cast<std::uint8_t>(
        coefficient->bclk_divider < 19U
            ? coefficient->bclk_divider - 1U
            : coefficient->bclk_divider);
    status = updateRegisterBits(
        reg::clock_manager_6,
        reg::bclk_divider_mask,
        bclk_value,
        timeout_ms);
    if (isError(status))
        return status;

    if (config_.clock_source == Es8311ClockSource::sclk_pin)
    {
        status = updateRegisterBits(
            reg::clock_manager_2,
            reg::clock_pre_multiplier_mask,
            3U << 3U,
            timeout_ms);
    }
    return status;
}

Status Es8311::configureWordLength(
    Es8311WordLength word_length,
    std::uint32_t timeout_ms) const
{
    std::uint8_t value{};
    switch (word_length)
    {
    case Es8311WordLength::bits16:
        value = 0x0C;
        break;
    case Es8311WordLength::bits24:
        value = 0x00;
        break;
    case Es8311WordLength::bits32:
        value = 0x10;
        break;
    default:
        return Status::invalid_argument;
    }

    Status status = updateRegisterBits(
        reg::dac_serial, reg::word_length_mask, value, timeout_ms);
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::adc_serial, reg::word_length_mask, value, timeout_ms);
    }
    return status;
}

Status Es8311::configureSerialFormat(
    Es8311SerialFormat format,
    std::uint32_t timeout_ms) const
{
    std::uint8_t value{};
    switch (format)
    {
    case Es8311SerialFormat::i2s:
        value = 0x00;
        break;
    case Es8311SerialFormat::left_justified:
        value = 0x01;
        break;
    case Es8311SerialFormat::dsp_a:
        value = 0x03;
        break;
    default:
        return Status::invalid_argument;
    }

    Status status = updateRegisterBits(
        reg::dac_serial, reg::serial_format_mask, value, timeout_ms);
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::adc_serial, reg::serial_format_mask, value, timeout_ms);
    }
    return status;
}

Status Es8311::startRaw(
    Es8311Mode mode,
    std::uint32_t timeout_ms) const
{
    if (!isValidMode(mode))
        return Status::invalid_argument;

    std::uint8_t dac_interface{};
    Status status = readRegisterRaw(reg::dac_serial, dac_interface, timeout_ms);
    if (isError(status))
        return status;
    std::uint8_t adc_interface{};
    status = readRegisterRaw(reg::adc_serial, adc_interface, timeout_ms);
    if (isError(status))
        return status;

    dac_interface = static_cast<std::uint8_t>(
        (dac_interface & static_cast<std::uint8_t>(~reg::serial_power_down_mask)) |
        reg::serial_power_down_mask);
    adc_interface = static_cast<std::uint8_t>(
        (adc_interface & static_cast<std::uint8_t>(~reg::serial_power_down_mask)) |
        reg::serial_power_down_mask);
    if (mode == Es8311Mode::encode || mode == Es8311Mode::both)
        adc_interface = static_cast<std::uint8_t>(
            adc_interface & static_cast<std::uint8_t>(~reg::serial_power_down_mask));
    if (mode == Es8311Mode::decode || mode == Es8311Mode::both)
        dac_interface = static_cast<std::uint8_t>(
            dac_interface & static_cast<std::uint8_t>(~reg::serial_power_down_mask));

    status = writeRegisterRaw(reg::dac_serial, dac_interface, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::adc_serial, adc_interface, timeout_ms);
    constexpr RegisterValue sequence[]{
        {reg::adc_17, 0xBF},
        {reg::system_0e, 0x02},
        {reg::system_12, 0x00},
        {reg::system_14, 0x1A},
    };
    if (isOk(status))
        status = writeSequence(sequence, 4, timeout_ms);
    if (isError(status))
        return status;

    status = updateRegisterBits(
        reg::system_14,
        reg::dmic_enable_mask,
        config_.enable_dmic ? reg::dmic_enable_mask : 0,
        timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::system_0d, 0x01, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::adc_15, 0x40, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::dac_37, 0x48, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::gp_45, 0x00, timeout_ms);
    return status;
}

Status Es8311::suspend(std::uint32_t timeout_ms) const
{
    constexpr RegisterValue sequence[]{
        {reg::dac_volume, 0x00},
        {reg::adc_17, 0x00},
        {reg::system_0e, 0xFF},
        {reg::system_12, 0x02},
        {reg::system_14, 0x00},
        {reg::system_0d, 0xFA},
        {reg::adc_15, 0x00},
        {reg::dac_37, 0x08},
        {reg::gp_45, 0x01},
    };
    return writeSequence(
        sequence,
        static_cast<std::uint32_t>(sizeof(sequence) / sizeof(sequence[0])),
        timeout_ms);
}

Status Es8311::setMutedRaw(bool muted, std::uint32_t timeout_ms)
{
    std::uint8_t dac_control{};
    Status status = readRegisterRaw(reg::dac_31, dac_control, timeout_ms);
    if (isError(status))
        return status;

    dac_control = static_cast<std::uint8_t>(dac_control & 0x9FU);
    if (muted)
    {
        if (!volume_known_)
        {
            status = readRegisterRaw(reg::dac_volume, volume_register_, timeout_ms);
            if (isError(status))
                return status;
            volume_known_ = true;
        }
        status = writeRegisterRaw(reg::system_12, 0x02, timeout_ms);
        if (isOk(status))
        {
            status = writeRegisterRaw(
                reg::dac_31,
                static_cast<std::uint8_t>(dac_control | reg::dac_mute_mask),
                timeout_ms);
        }
        if (isOk(status))
            status = writeRegisterRaw(reg::dac_volume, 0x00, timeout_ms);
        if (isOk(status))
            status = writeRegisterRaw(reg::dac_37, 0x08, timeout_ms);
        return status;
    }

    status = writeRegisterRaw(reg::dac_31, dac_control, timeout_ms);
    if (isOk(status) && volume_known_)
        status = writeRegisterRaw(reg::dac_volume, volume_register_, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::system_12, 0x00, timeout_ms);
    return status;
}
}
