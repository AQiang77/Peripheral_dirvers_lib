/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::audio
{
enum class Es8389SerialFormat : std::uint8_t
{
    i2s,
    left_justified,
    dsp_a,
    dsp_b,
};

enum class Es8389WordLength : std::uint8_t
{
    bits16 = 16,
    bits18 = 18,
    bits20 = 20,
    bits24 = 24,
    bits32 = 32,
};

enum class Es8389MicrophoneChannel : std::uint8_t
{
    left = 0x01,
    right = 0x02,
    both = 0x03,
};

enum class Es8389MicrophoneGain : std::uint8_t
{
    db0 = 0x00,
    db3_5 = 0x01,
    db6_5 = 0x02,
    db9_5 = 0x03,
    db12_5 = 0x06,
    db15_5 = 0x07,
    db18_5 = 0x08,
    db21_5 = 0x09,
    db24_5 = 0x0A,
    db27_5 = 0x0B,
    db30_5 = 0x0C,
    db33_5 = 0x0D,
    db36_5 = 0x0E,
};

enum class Es8389MicrophoneInput : std::uint8_t
{
    differential = 0x01,
    primary_single_ended = 0x05,
    secondary_single_ended = 0x06,
};

struct Es8389Config
{
    bool master_mode{false};
    bool use_mclk{true};
    bool invert_mclk{false};
    bool invert_sclk{false};
    bool no_dac_reference{false};
    bool low_power_analog_drive{false};
    bool enable_after_initialization{false};
    std::uint16_t mclk_divider{256};
    Es8389MicrophoneInput left_input{Es8389MicrophoneInput::differential};
    Es8389MicrophoneInput right_input{Es8389MicrophoneInput::differential};
};

struct Es8389SampleConfig
{
    std::uint32_t sample_rate_hz{48000};
    Es8389WordLength word_length{Es8389WordLength::bits16};
    Es8389SerialFormat format{Es8389SerialFormat::i2s};

    // Zero preserves the codec's current external-MCLK clock coefficients.
    std::uint32_t mclk_frequency_hz{};
};

class Es8389
{
public:
    // The data sheet's 8-bit address 0x20 corresponds to this 7-bit address.
    static constexpr std::uint16_t defaultI2cAddress = 0x10;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr float minimumVolumeDb = -95.5F;
    static constexpr float maximumVolumeDb = 32.0F;

    Es8389(I2cDevice &device, Delay &delay) noexcept;

    [[nodiscard]] Status initialize(const Es8389Config &config = {});
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status configureSample(
        const Es8389SampleConfig &config,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] bool isEnabled() const noexcept;

    [[nodiscard]] Status setMuted(
        bool muted,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readMuted(
        bool &muted,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setVolumeDb(
        float decibels,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readVolumeDb(
        float &decibels,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setMicrophoneGain(
        Es8389MicrophoneGain gain,
        Es8389MicrophoneChannel channels = Es8389MicrophoneChannel::both,
        std::uint32_t timeout_ms = 100);

    [[nodiscard]] Status readChipId(
        std::uint16_t &chip_id,
        std::uint32_t timeout_ms = 100) const;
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
    [[nodiscard]] Status setBiasOn(std::uint32_t timeout_ms) const;
    [[nodiscard]] Status setBiasStandby(std::uint32_t timeout_ms) const;
    [[nodiscard]] Status suspend(std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureClock(
        std::uint32_t sample_rate_hz,
        std::uint32_t mclk_frequency_hz,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureWordLength(
        Es8389WordLength word_length,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status configureSerialFormat(
        Es8389SerialFormat format,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    Delay &delay_;
    Es8389Config config_{};
    bool initialized_{};
    bool enabled_{};
};
}
