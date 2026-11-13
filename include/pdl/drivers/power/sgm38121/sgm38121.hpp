#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::power
{
enum class Sgm38121Channel : std::uint8_t
{
    dvdd1 = 0,
    dvdd2 = 1,
    avdd1 = 2,
    avdd2 = 3,
};

enum class Sgm38121SequenceSlot : std::uint8_t
{
    none = 0,
    slot_1 = 1,
    slot_2 = 2,
    slot_3 = 3,
    slot_4 = 4,
    slot_5 = 5,
    slot_6 = 6,
    slot_7 = 7,
};

enum class Sgm38121SequenceSpeed : std::uint8_t
{
    milliseconds_2 = 0x00,
    milliseconds_1 = 0x40,
    microseconds_500 = 0x80,
    microseconds_250 = 0xC0,
};

enum class Sgm38121SequenceState : std::uint8_t
{
    standby = 0x00,
    power_up = 0x10,
    shutdown = 0x20,
};

class Sgm38121
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x28;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;

    static constexpr std::uint16_t minimumDvddMillivolts = 528;
    static constexpr std::uint16_t maximumDvddMillivolts = 1504;
    static constexpr std::uint16_t minimumAvddMillivolts = 1504;
    static constexpr std::uint16_t maximumAvddMillivolts = 3424;
    static constexpr std::uint16_t voltageStepMillivolts = 8;

    explicit Sgm38121(I2cDevice &device) noexcept;

    // Initialization registers the transport and verifies communication by
    // reading the chip revision. It does not configure or enable any rail.
    [[nodiscard]] Status initialize();
    // Deinitialization does not shut down enabled rails. The BSP must apply
    // its required shutdown policy before releasing the transport.
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status readChipRevision(
        std::uint8_t &revision,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setChannelEnabled(
        Sgm38121Channel channel,
        bool enabled,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setAllChannelsEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readEnabledChannels(
        std::uint8_t &channel_mask,
        std::uint32_t timeout_ms = 100) const;

    // DVDD range is 528..1504 mV; AVDD range is 1504..3424 mV.
    // Values are quantized down to the nearest 8 mV register step.
    // Change a rail voltage only when allowed by the powered peripheral.
    [[nodiscard]] Status setOutputVoltageMv(
        Sgm38121Channel channel,
        std::uint16_t millivolts,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readOutputVoltageMv(
        Sgm38121Channel channel,
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms = 100) const;

    // Slots 1..7 select the rail's hardware sequence position; none removes
    // the rail from automatic sequencing. Sequence state changes can enable
    // or disable multiple power rails and must follow the board power policy.
    [[nodiscard]] Status setSequenceSlot(
        Sgm38121Channel channel,
        Sgm38121SequenceSlot slot,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setSequenceSpeed(
        Sgm38121SequenceSpeed speed,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setSequenceState(
        Sgm38121SequenceState state,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status powerUpSequence(
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status shutdownSequence(
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status enterStandby(
        std::uint32_t timeout_ms = 100) const;

    // Discharge controls can actively pull a disabled rail down. Enable them
    // only when the attached peripheral permits that shutdown behavior.
    [[nodiscard]] Status setManualDischargeEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setChannelDischargeEnabled(
        Sgm38121Channel channel,
        bool enabled,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setWakeupEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100) const;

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

    I2cDevice &device_;
    bool initialized_{};
};
}
