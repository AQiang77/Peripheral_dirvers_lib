#pragma once

#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::motor
{
enum class Drv2605Actuator : std::uint8_t
{
    erm,
    lra,
};

enum class Drv2605DeviceId : std::uint8_t
{
    drv2605 = 0x03,
    drv2604 = 0x04,
    drv2605x = 0x05,
    drv2604l = 0x06,
    drv2605l = 0x07,
    unknown = 0xFF,
};

enum class Drv2605Mode : std::uint8_t
{
    internal_trigger = 0x00,
    external_trigger_edge = 0x01,
    external_trigger_level = 0x02,
    pwm_analog = 0x03,
    audio_to_vibe = 0x04,
    real_time_playback = 0x05,
    diagnostics = 0x06,
    auto_calibration = 0x07,
    standby = 0x40,
};

[[nodiscard]] constexpr std::uint8_t drv2605ErmRatedVoltageRegister(
    std::uint16_t millivolts) noexcept
{
    const std::uint32_t value =
        (static_cast<std::uint32_t>(millivolts) * 1000U + 10665U) / 21330U;
    return static_cast<std::uint8_t>(value > 0xFFU ? 0xFFU : value);
}

[[nodiscard]] constexpr std::uint8_t drv2605ErmOverdriveClampRegister(
    std::uint16_t millivolts) noexcept
{
    const std::uint32_t value =
        (static_cast<std::uint32_t>(millivolts) * 1000U + 10980U) / 21960U;
    return static_cast<std::uint8_t>(value > 0xFFU ? 0xFFU : value);
}

struct Drv2605Config
{
    Drv2605Actuator actuator{Drv2605Actuator::erm};
    std::uint8_t waveform_library{1};
    std::uint8_t rated_voltage_register{
        drv2605ErmRatedVoltageRegister(3000)};
    std::uint8_t overdrive_clamp_register{
        drv2605ErmOverdriveClampRegister(3300)};
    bool open_loop{true};
    bool auto_calibrate{false};
};

struct Drv2605CalibrationResult
{
    std::uint8_t compensation{};
    std::uint8_t back_emf{};
    std::uint8_t feedback_control{};
    bool diagnostic_failed{};
};

class Drv2605
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x5A;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint8_t minimumEffectId = 1;
    static constexpr std::uint8_t maximumEffectId = 117;
    static constexpr std::size_t sequenceSlots = 8;
    static constexpr std::uint8_t rtpStop = 0x00;
    static constexpr std::uint8_t rtpMaximumForward = 0x7F;

    explicit Drv2605(I2cDevice &device) noexcept;

    [[nodiscard]] Status initialize(const Drv2605Config &config = {});
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status readDeviceId(
        Drv2605DeviceId &device_id,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readStatus(
        std::uint8_t &status,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setMode(
        Drv2605Mode mode,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readMode(
        Drv2605Mode &mode,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setStandby(
        bool standby,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setActuatorType(
        Drv2605Actuator actuator,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readActuatorType(
        Drv2605Actuator &actuator,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status selectWaveformLibrary(
        std::uint8_t library,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setRatedVoltageRegister(
        std::uint8_t value,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setOverdriveClampRegister(
        std::uint8_t value,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setOpenLoop(
        bool enabled,
        Drv2605Actuator actuator,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status playEffect(
        std::uint8_t effect_id,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setSequence(
        const std::uint8_t *effects,
        std::size_t effect_count,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status clearSequence(
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status playSequence(
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status stop(
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status isPlaying(
        bool &playing,
        std::uint32_t timeout_ms = 100) const;

    // The value is the raw signed RTP register byte. Zero stops RTP output.
    [[nodiscard]] Status setRealtimeValue(
        std::uint8_t value,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readRealtimeValue(
        std::uint8_t &value,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status autoCalibrate(
        std::uint32_t calibration_timeout_ms = 1000,
        std::uint32_t transaction_timeout_ms = 100) const;
    // A diagnostic failure returns invalid_data and still fills result.
    [[nodiscard]] Status autoCalibrate(
        Drv2605CalibrationResult &result,
        std::uint32_t calibration_timeout_ms = 1000,
        std::uint32_t transaction_timeout_ms = 100) const;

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
    [[nodiscard]] Status updateRegisterBits(
        std::uint8_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status runAutoCalibration(
        Drv2605CalibrationResult *result,
        std::uint32_t calibration_timeout_ms,
        std::uint32_t transaction_timeout_ms) const;

    I2cDevice &device_;
    bool initialized_{};
};
}
