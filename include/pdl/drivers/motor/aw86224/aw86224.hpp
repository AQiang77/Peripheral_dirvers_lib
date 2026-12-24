#pragma once

#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::motor
{
enum class Aw86224PlayMode : std::uint8_t
{
    ram = 0,
    rtp = 1,
    continuous = 2,
};

enum class Aw86224State : std::uint8_t
{
    standby = 0x00,
    continuous = 0x06,
    ram = 0x07,
    rtp = 0x08,
    trigger = 0x09,
    brake = 0x0B,
    unknown = 0xFF,
};

enum class Aw86224SampleRate : std::uint8_t
{
    rate24Khz = 0,
    rate48Khz = 1,
    rate12Khz = 2,
};

struct Aw86224Config
{
    Aw86224SampleRate sample_rate{Aw86224SampleRate::rate12Khz};
    std::uint8_t gain{0x80};
    bool dc_protection{true};
};

class Aw86224 final
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x58;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint8_t minimumWaveformId = 1;
    static constexpr std::uint8_t maximumWaveformId = 127;

    // Power, reset and I2C bus lifetime are owned by the BSP/application.
    // The device and delay objects must outlive this driver.
    Aw86224(I2cDevice &device, Delay &delay) noexcept;
    Aw86224(const Aw86224 &) = delete;
    Aw86224 &operator=(const Aw86224 &) = delete;

    [[nodiscard]] Status initialize(const Aw86224Config &config = {});
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

    [[nodiscard]] Status readChipId(
        std::uint8_t &chip_id,
        std::uint32_t timeout_ms = 100) const;
    // size is limited to the 16-bit waveform length used by the reference
    // implementation and replaces the device RAM contents.
    [[nodiscard]] Status loadWaveform(
        const std::uint8_t *waveform,
        std::size_t size,
        std::uint32_t timeout_ms = 100);
    // Gain is the raw PLAYCFG2 code. The reference default is 0x80.
    [[nodiscard]] Status setGain(
        std::uint8_t gain,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] std::uint8_t gain() const noexcept { return gain_; }

    // loop is encoded in four bits. Values above 15 are limited to 15.
    [[nodiscard]] Status playRam(
        std::uint8_t waveform_id,
        std::uint8_t loop,
        bool auto_brake,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status playRtp(
        const std::uint8_t *data,
        std::size_t size,
        bool auto_brake,
        std::uint32_t timeout_ms = 100);
    // f0_tenths_hz is expressed in Hz multiplied by ten. Strength above
    // 127 is limited to 127. A nonzero duration blocks, then stops play.
    [[nodiscard]] Status playContinuous(
        std::uint32_t f0_tenths_hz,
        std::uint32_t duration_ms,
        std::uint8_t strength,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status stop(std::uint32_t timeout_ms = 100);

    // The returned frequency is expressed in Hz multiplied by ten.
    [[nodiscard]] Status detectF0(
        std::uint32_t &f0_tenths_hz,
        std::uint32_t timeout_ms = 100);
    // The reference accepts measured F0 within ±7% of the expected value.
    [[nodiscard]] Status calibrateF0(
        std::uint32_t expected_f0_tenths_hz,
        std::uint32_t measured_f0_tenths_hz,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status measureResistanceMilliohms(
        std::uint32_t &resistance_milliohms,
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status measureBatteryVoltageMv(
        std::uint32_t &voltage_mv,
        std::uint32_t timeout_ms = 100);

    [[nodiscard]] Status readState(
        std::uint8_t &state,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readState(
        Aw86224State &state,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status isPlaying(
        bool &playing,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status waitForCompletion(std::uint32_t timeout_ms);

    [[nodiscard]] Status playRamShort(
        std::uint8_t waveform_id,
        bool auto_brake,
        std::uint32_t timeout_ms = 100);
    // loop==0 selects the infinite-loop encoding. Values 15 and above are
    // limited to the longest finite-loop encoding (14).
    [[nodiscard]] Status playRamLong(
        std::uint8_t waveform_id,
        std::uint8_t loop,
        bool auto_brake,
        std::uint32_t timeout_ms = 100);

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegister(
        std::uint8_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegister(
        std::uint8_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeBurst(
        std::uint8_t address,
        const std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status updateRegisterBits(
        std::uint8_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status waitForState(
        std::uint8_t expected_state,
        std::uint32_t timeout_ms);
    [[nodiscard]] Status setPlayMode(
        Aw86224PlayMode mode,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status setAutoBrake(
        bool enabled,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status setClock(
        bool enabled,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status setGainBypass(
        bool enabled,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status setForceStandby(
        bool enabled,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    Delay &delay_;
    bool initialized_{};
    std::uint8_t gain_{0x80};
    std::uint32_t calibrated_f0_tenths_hz_{};
};
}
