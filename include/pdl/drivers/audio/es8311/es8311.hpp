/*
 * SPDX-FileCopyrightText: 2026 OpenAI
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::audio
{
enum class Es8311ClockSource : std::uint8_t
{
    mclk_pin,
    sclk_pin,
};

enum class Es8311SerialFormat : std::uint8_t
{
    i2s,
    left_justified,
    dsp_a,
};

enum class Es8311WordLength : std::uint8_t
{
    bits16 = 16,
    bits24 = 24,
    bits32 = 32,
};

enum class Es8311Mode : std::uint8_t
{
    encode,
    decode,
    both,
};

// Register codes documented by ES8311 for the microphone PGA.
enum class Es8311MicrophoneGain : std::uint8_t
{
    db0 = 0x00,
    db6 = 0x01,
    db12 = 0x02,
    db18 = 0x03,
    db24 = 0x04,
    db30 = 0x05,
    db36 = 0x06,
    db42 = 0x07,
};

struct Es8311Config
{
    bool master_mode{false};
    Es8311ClockSource clock_source{Es8311ClockSource::mclk_pin};
    bool invert_mclk{false};
    bool invert_sclk{false};
    bool enable_dmic{false};
    bool enable_after_initialization{false};
    std::uint16_t mclk_divider{256};
};

struct Es8311SampleConfig
{
    std::uint32_t sample_rate_hz{48000};
    Es8311WordLength word_length{Es8311WordLength::bits16};
    Es8311SerialFormat format{Es8311SerialFormat::i2s};

    // Zero derives MCLK from sample_rate_hz * Es8311Config::mclk_divider.
    std::uint32_t mclk_frequency_hz{};
};

class Es8311
{
public:
    // The reference uses the 7-bit I2C address 0x18.
    static constexpr std::uint16_t defaultI2cAddress = 0x18;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;

    explicit Es8311(I2cDevice &device) noexcept;

    [[nodiscard]] Status initialize(
        const Es8311Config &config = {},
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize(std::uint32_t timeout_ms = 100);
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status configureSample(
        const Es8311SampleConfig &config,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setEnabled(
        bool enabled,
        Es8311Mode mode = Es8311Mode::both,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] bool isEnabled() const noexcept;

    [[nodiscard]] Status setMuted(
        bool muted,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readMuted(
        bool &muted,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setVolumePercent(
        std::uint8_t percent,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readVolumePercent(
        std::uint8_t &percent,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setMicrophoneGain(
        Es8311MicrophoneGain gain,
        std::uint32_t timeout_ms = 100);

    // Raw register access is an intentional bring-up and diagnostics extension.
    [[nodiscard]] Status readRegister(
        std::uint8_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status writeRegister(
        std::uint8_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms = 100) const;

private:
    struct RegisterValue
    {
        std::uint8_t address;
        std::uint8_t value;
    };

    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegisterRaw(
        std::uint8_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegisterRaw(
        std::uint8_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status updateRegisterBits(
        std::uint8_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeSequence(
        const RegisterValue *sequence,
        std::uint32_t count,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureClock(
        std::uint32_t sample_rate_hz,
        std::uint32_t mclk_frequency_hz,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureWordLength(
        Es8311WordLength word_length,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureSerialFormat(
        Es8311SerialFormat format,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status startRaw(
        Es8311Mode mode,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status suspend(std::uint32_t timeout_ms) const;
    [[nodiscard]] Status setMutedRaw(
        bool muted,
        std::uint32_t timeout_ms);

    I2cDevice &device_;
    Es8311Config config_{};
    std::uint8_t volume_register_{};
    bool volume_known_{};
    bool initialized_{};
    bool enabled_{};
    bool muted_{};
    Es8311Mode mode_{Es8311Mode::both};
};
}
