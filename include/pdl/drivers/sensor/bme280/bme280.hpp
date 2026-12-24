#pragma once

#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::sensor
{
enum class Bme280Mode : std::uint8_t
{
    sleep = 0x00,
    forced = 0x01,
    normal = 0x03,
};

enum class Bme280Oversampling : std::uint8_t
{
    skipped = 0x00,
    x1 = 0x01,
    x2 = 0x02,
    x4 = 0x03,
    x8 = 0x04,
    x16 = 0x05,
};

enum class Bme280Filter : std::uint8_t
{
    off = 0x00,
    x2 = 0x01,
    x4 = 0x02,
    x8 = 0x03,
    x16 = 0x04,
};

enum class Bme280Standby : std::uint8_t
{
    ms_0_5 = 0x00,
    ms_62_5 = 0x01,
    ms_125 = 0x02,
    ms_250 = 0x03,
    ms_500 = 0x04,
    ms_1000 = 0x05,
    ms_10 = 0x06,
    ms_20 = 0x07,
};

struct Bme280Config
{
    Bme280Mode mode{Bme280Mode::normal};
    Bme280Oversampling temperature_oversampling{Bme280Oversampling::x2};
    Bme280Oversampling pressure_oversampling{Bme280Oversampling::x2};
    Bme280Oversampling humidity_oversampling{Bme280Oversampling::x1};
    Bme280Filter filter{Bme280Filter::x16};
    Bme280Standby standby{Bme280Standby::ms_10};
};

struct Bme280Measurement
{
    float temperature_c{};
    float pressure_pa{};
    float humidity_percent{};
};

class Bme280
{
public:
    static constexpr std::uint16_t lowI2cAddress = 0x76;
    static constexpr std::uint16_t highI2cAddress = 0x77;
    static constexpr std::uint16_t defaultI2cAddress = lowI2cAddress;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint8_t expectedChipId = 0x60;

    // Construct the chip after the I2C bus and device transport have been
    // initialized. The transport owns the selected 0x76 or 0x77 address.
    Bme280(I2cDevice &device, Delay &delay) noexcept;

    [[nodiscard]] Status initialize(
        const Bme280Config &config = {},
        std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status configure(
        const Bme280Config &config,
        std::uint32_t timeout_ms = 100);

    // Re-triggers a conversion when the configured mode is forced. In sleep or
    // normal mode this is a successful no-op, matching the chip's state model.
    [[nodiscard]] Status takeForcedMeasurement(
        std::uint32_t timeout_ms = 2000);

    [[nodiscard]] Status readTemperatureC(
        float &temperature_c,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readPressurePa(
        float &pressure_pa,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readHumidityPercent(
        float &humidity_percent,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readMeasurement(
        Bme280Measurement &measurement,
        std::uint32_t timeout_ms = 100) const;

private:
    struct Calibration
    {
        std::uint16_t dig_T1{};
        std::int16_t dig_T2{};
        std::int16_t dig_T3{};
        std::uint16_t dig_P1{};
        std::int16_t dig_P2{};
        std::int16_t dig_P3{};
        std::int16_t dig_P4{};
        std::int16_t dig_P5{};
        std::int16_t dig_P6{};
        std::int16_t dig_P7{};
        std::int16_t dig_P8{};
        std::int16_t dig_P9{};
        std::uint8_t dig_H1{};
        std::int16_t dig_H2{};
        std::uint8_t dig_H3{};
        std::int16_t dig_H4{};
        std::int16_t dig_H5{};
        std::int8_t dig_H6{};
    };

    struct RawMeasurement
    {
        std::uint32_t pressure{};
        std::uint32_t temperature{};
        std::uint16_t humidity{};
    };

    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status readRegister(
        std::uint8_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readRegisters(
        std::uint8_t address,
        std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status writeRegister(
        std::uint8_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readCalibration(std::uint32_t timeout_ms);
    [[nodiscard]] Status waitForCalibration(std::uint32_t timeout_ms);
    [[nodiscard]] Status readRawMeasurement(
        RawMeasurement &raw,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status compensateTemperature(
        std::uint32_t adc_temperature,
        float &temperature_c) const;
    [[nodiscard]] Status compensatePressure(
        std::uint32_t adc_pressure,
        float &pressure_pa) const;
    [[nodiscard]] Status compensateHumidity(
        std::uint16_t adc_humidity,
        float &humidity_percent) const;

    I2cDevice &device_;
    Delay &delay_;
    Bme280Config config_{};
    Calibration calibration_{};
    mutable std::int32_t t_fine_{};
    bool initialized_{};
};
}

