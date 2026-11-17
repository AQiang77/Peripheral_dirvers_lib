/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::audio
{
enum class Es7210Microphone : std::uint8_t
{
    none = 0x00,
    mic1 = 0x01,
    mic2 = 0x02,
    mic3 = 0x04,
    mic4 = 0x08,
};

[[nodiscard]] constexpr Es7210Microphone operator|(
    Es7210Microphone left,
    Es7210Microphone right) noexcept
{
    return static_cast<Es7210Microphone>(
        static_cast<std::uint8_t>(left) |
        static_cast<std::uint8_t>(right));
}

[[nodiscard]] constexpr Es7210Microphone operator&(
    Es7210Microphone left,
    Es7210Microphone right) noexcept
{
    return static_cast<Es7210Microphone>(
        static_cast<std::uint8_t>(left) &
        static_cast<std::uint8_t>(right));
}

enum class Es7210MclkSource : std::uint8_t
{
    pad,
    clock_doubler,
};

enum class Es7210SerialFormat : std::uint8_t
{
    i2s,
    left_justified,
    dsp_a,
    dsp_b,
};

enum class Es7210WordLength : std::uint8_t
{
    bits16 = 16,
    bits24 = 24,
    bits32 = 32,
};

enum class Es7210MicrophoneGain : std::uint8_t
{
    db0 = 0x00,
    db3 = 0x01,
    db6 = 0x02,
    db9 = 0x03,
    db12 = 0x04,
    db15 = 0x05,
    db18 = 0x06,
    db21 = 0x07,
    db24 = 0x08,
    db27 = 0x09,
    db30 = 0x0A,
    db33 = 0x0B,
    db34_5 = 0x0C,
    db36 = 0x0D,
    db37_5 = 0x0E,
};

struct Es7210Config
{
    bool master_mode{false};
    Es7210Microphone microphones{
        Es7210Microphone::mic1 | Es7210Microphone::mic2};
    Es7210MclkSource mclk_source{Es7210MclkSource::pad};
    std::uint16_t mclk_divider{256};
    Es7210MicrophoneGain microphone_gain{Es7210MicrophoneGain::db30};
    bool enable_after_initialization{false};
};

struct Es7210SampleConfig
{
    std::uint32_t sample_rate_hz{48000};
    Es7210WordLength word_length{Es7210WordLength::bits16};
    Es7210SerialFormat format{Es7210SerialFormat::i2s};
};

class Es7210
{
public:
    // ES7210 documentation uses the 8-bit write address 0x80. PDL uses 7-bit addresses.
    static constexpr std::uint16_t defaultI2cAddress = 0x40;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 100000;
    static constexpr Es7210Microphone allMicrophones{
        static_cast<Es7210Microphone>(0x0F)};

    explicit Es7210(I2cDevice &device) noexcept;

    [[nodiscard]] Status initialize(
        const Es7210Config &config = {},
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize(std::uint32_t timeout_ms = 100);
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status configureSample(
        const Es7210SampleConfig &config,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] bool isEnabled() const noexcept;

    [[nodiscard]] Status setMuted(
        bool muted,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readMuted(
        bool &muted,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setMicrophoneGain(
        Es7210MicrophoneGain gain,
        // none applies the gain to every microphone selected at initialization.
        Es7210Microphone microphones = Es7210Microphone::none,
        std::uint32_t timeout_ms = 100);

    // Extension hook for board bring-up and undocumented device features.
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
    [[nodiscard]] Status updateRegisterBitsRaw(
        std::uint8_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeSequenceRaw(
        const RegisterValue *sequence,
        std::uint32_t count,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureMicrophonesRaw(
        Es7210Microphone microphones,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureClockRaw(
        std::uint32_t sample_rate_hz,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureWordLengthRaw(
        Es7210WordLength word_length,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureSerialFormatRaw(
        Es7210SerialFormat format,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status startRaw(std::uint32_t timeout_ms) const;
    [[nodiscard]] Status stopRaw(std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    Es7210Config config_{};
    Es7210MicrophoneGain microphone_gains_[4]{};
    std::uint8_t active_clock_register_{};
    bool initialized_{};
    bool enabled_{};
};
}
