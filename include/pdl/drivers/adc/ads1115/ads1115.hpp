/**
 * MIT License
 *
 * Copyright (c) 2026
 */
#pragma once

#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::adc
{
/** ADS1115 7-bit I2C address selected by the ADDR pin. */
enum class Ads1115Address : std::uint8_t
{
    gnd = 0x48,
    vcc = 0x49,
    sda = 0x4A,
    scl = 0x4B,
};

enum class Ads1115Input : std::uint8_t
{
    ain0_ain1 = 0x00,
    ain0_ain3 = 0x01,
    ain1_ain3 = 0x02,
    ain2_ain3 = 0x03,
    ain0_gnd = 0x04,
    ain1_gnd = 0x05,
    ain2_gnd = 0x06,
    ain3_gnd = 0x07,
};

enum class Ads1115Range : std::uint8_t
{
    fs_6v144 = 0x00,
    fs_4v096 = 0x01,
    fs_2v048 = 0x02,
    fs_1v024 = 0x03,
    fs_0v512 = 0x04,
    fs_0v256 = 0x05,
};

enum class Ads1115DataRate : std::uint8_t
{
    sps_8 = 0x00,
    sps_16 = 0x01,
    sps_32 = 0x02,
    sps_64 = 0x03,
    sps_128 = 0x04,
    sps_250 = 0x05,
    sps_475 = 0x06,
    sps_860 = 0x07,
};

enum class Ads1115ComparatorMode : std::uint8_t
{
    traditional = 0x00,
    window = 0x01,
};

enum class Ads1115ComparatorPolarity : std::uint8_t
{
    active_low = 0x00,
    active_high = 0x01,
};

enum class Ads1115ComparatorQueue : std::uint8_t
{
    after_1_conversion = 0x00,
    after_2_conversions = 0x01,
    after_4_conversions = 0x02,
    disabled = 0x03,
};

struct Ads1115ComparatorConfig
{
    bool enabled{};
    Ads1115ComparatorMode mode{Ads1115ComparatorMode::traditional};
    Ads1115ComparatorPolarity polarity{Ads1115ComparatorPolarity::active_low};
    bool latched{};
    Ads1115ComparatorQueue queue{Ads1115ComparatorQueue::disabled};
};

struct Ads1115Config
{
    Ads1115Input input{Ads1115Input::ain0_ain1};
    Ads1115Range range{Ads1115Range::fs_2v048};
    Ads1115DataRate data_rate{Ads1115DataRate::sps_128};
    bool continuous{};
    Ads1115ComparatorConfig comparator{};
};

struct Ads1115Measurement
{
    std::int16_t raw{};
    float voltage_v{};
};

class Ads1115
{
public:
    static constexpr std::uint16_t defaultI2cAddress =
        static_cast<std::uint16_t>(Ads1115Address::gnd);
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000U;

    Ads1115(I2cDevice &device, Delay &delay) noexcept;

    [[nodiscard]] Status initialize(
        const Ads1115Config &config = {},
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status configure(
        const Ads1115Config &config,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status readConfiguration(
        Ads1115Config &config,
        std::uint32_t timeout_ms = 100U);

    [[nodiscard]] Status setInput(
        Ads1115Input input,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status getInput(
        Ads1115Input &input,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status setRange(
        Ads1115Range range,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status getRange(
        Ads1115Range &range,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status setDataRate(
        Ads1115DataRate rate,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status getDataRate(
        Ads1115DataRate &rate,
        std::uint32_t timeout_ms = 100U);

    [[nodiscard]] Status startContinuous(std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status stopContinuous(std::uint32_t timeout_ms = 100U);
    // The timeout must cover the selected conversion period. At 8 SPS this is
    // approximately 125 ms, so the default timeout is suitable for rates of
    // 16 SPS and above.
    [[nodiscard]] Status readSingle(
        Ads1115Measurement &measurement,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status readContinuous(
        Ads1115Measurement &measurement,
        std::uint32_t timeout_ms = 100U);

    [[nodiscard]] Status setComparatorEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status setComparatorMode(
        Ads1115ComparatorMode mode,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status setComparatorPolarity(
        Ads1115ComparatorPolarity polarity,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status setComparatorLatched(
        bool latched,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status setComparatorQueue(
        Ads1115ComparatorQueue queue,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status getComparator(
        Ads1115ComparatorConfig &comparator,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status setComparatorThresholds(
        std::int16_t low,
        std::int16_t high,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status getComparatorThresholds(
        std::int16_t &low,
        std::int16_t &high,
        std::uint32_t timeout_ms = 100U);

    /** Convert a signed ADC code using the currently configured PGA range. */
    [[nodiscard]] Status rawToVoltage(
        std::int16_t raw,
        float &voltage_v) const noexcept;
    /** Convert volts to a signed ADC code, with range checking and rounding. */
    [[nodiscard]] Status voltageToRaw(
        float voltage_v,
        std::int16_t &raw) const noexcept;

    /** Raw register access for documented ADS1115 extensions. Registers are 0..3. */
    [[nodiscard]] Status readRawRegister(
        std::uint8_t reg,
        std::uint16_t &value,
        std::uint32_t timeout_ms = 100U);
    [[nodiscard]] Status writeRawRegister(
        std::uint8_t reg,
        std::uint16_t value,
        std::uint32_t timeout_ms = 100U);

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegister(
        std::uint8_t reg,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegister(
        std::uint8_t reg,
        std::uint16_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readConfigWord(
        std::uint16_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeConfigWord(
        std::uint16_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status updateConfig(
        std::uint16_t mask,
        std::uint16_t value,
        std::uint32_t timeout_ms);
    [[nodiscard]] Status decodeConfig(
        std::uint16_t word,
        Ads1115Config &config) const noexcept;
    [[nodiscard]] std::uint16_t encodeConfig(
        const Ads1115Config &config) const noexcept;

    I2cDevice &device_;
    Delay &delay_;
    Ads1115Config config_{};
    bool initialized_{};
    bool continuous_{};
};
}
