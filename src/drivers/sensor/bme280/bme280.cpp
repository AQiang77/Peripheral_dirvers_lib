#include <pdl/drivers/sensor/bme280/bme280.hpp>

#include <cstddef>
#include <cstdint>

#include <pdl/core/log.hpp>

#include "bme280_registers.hpp"

namespace
{
namespace reg = pdl::sensor::bme280_registers;
using pdl::sensor::Bme280Config;
using pdl::sensor::Bme280Filter;
using pdl::sensor::Bme280Mode;
using pdl::sensor::Bme280Oversampling;
using pdl::sensor::Bme280Standby;

constexpr std::uint32_t resetDelayMs = 2;
constexpr std::uint32_t pollIntervalMs = 1;

bool isValidMode(Bme280Mode value) noexcept
{
    return value == Bme280Mode::sleep || value == Bme280Mode::forced ||
           value == Bme280Mode::normal;
}

bool isValidOversampling(Bme280Oversampling value) noexcept
{
    switch (value)
    {
    case Bme280Oversampling::skipped:
    case Bme280Oversampling::x1:
    case Bme280Oversampling::x2:
    case Bme280Oversampling::x4:
    case Bme280Oversampling::x8:
    case Bme280Oversampling::x16:
        return true;
    default:
        return false;
    }
}

bool isValidFilter(Bme280Filter value) noexcept
{
    switch (value)
    {
    case Bme280Filter::off:
    case Bme280Filter::x2:
    case Bme280Filter::x4:
    case Bme280Filter::x8:
    case Bme280Filter::x16:
        return true;
    default:
        return false;
    }
}

bool isValidStandby(Bme280Standby value) noexcept
{
    switch (value)
    {
    case Bme280Standby::ms_0_5:
    case Bme280Standby::ms_62_5:
    case Bme280Standby::ms_125:
    case Bme280Standby::ms_250:
    case Bme280Standby::ms_500:
    case Bme280Standby::ms_1000:
    case Bme280Standby::ms_10:
    case Bme280Standby::ms_20:
        return true;
    default:
        return false;
    }
}

bool isValidConfig(const Bme280Config &config) noexcept
{
    return isValidMode(config.mode) &&
           isValidOversampling(config.temperature_oversampling) &&
           isValidOversampling(config.pressure_oversampling) &&
           isValidOversampling(config.humidity_oversampling) &&
           isValidFilter(config.filter) && isValidStandby(config.standby);
}

std::uint16_t decodeLe16(const std::uint8_t *data) noexcept
{
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[0]) |
        (static_cast<std::uint16_t>(data[1]) << 8U));
}

std::int16_t decodeSignedLe16(const std::uint8_t *data) noexcept
{
    return static_cast<std::int16_t>(decodeLe16(data));
}

std::int16_t decodeSigned12(std::uint16_t value) noexcept
{
    value &= 0x0FFFU;
    if ((value & 0x0800U) != 0U)
        value |= 0xF000U;
    return static_cast<std::int16_t>(value);
}
}

namespace pdl::sensor
{
Bme280::Bme280(I2cDevice &device, Delay &delay) noexcept
    : device_(device), delay_(delay)
{
}

Status Bme280::initialize(const Bme280Config &config, std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0U || !isValidConfig(config))
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("BME280 transport initialization failed: %s", statusName(status));
        return status;
    }

    initialized_ = true;
    const auto fail = [this](Status failure) {
        const Status cleanup_status = device_.deinitialize();
        initialized_ = false;
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "BME280 transport cleanup failed: %s",
                statusName(cleanup_status));
        }
        return failure;
    };

    std::uint8_t chip_id{};
    status = readRegister(reg::chip_id, chip_id, timeout_ms);
    if (isError(status))
        return fail(status);
    if (chip_id != expectedChipId)
    {
        PDL_LOGE(
            "Unexpected BME280 chip ID: 0x%02X",
            static_cast<unsigned int>(chip_id));
        return fail(Status::device_not_found);
    }

    status = writeRegister(reg::soft_reset, reg::soft_reset_command, timeout_ms);
    if (isError(status))
        return fail(status);
    delay_.delayMilliseconds(resetDelayMs);

    status = waitForCalibration(timeout_ms);
    if (isError(status))
        return fail(status);
    status = readCalibration(timeout_ms);
    if (isError(status))
        return fail(status);
    if (calibration_.dig_P1 == 0U)
    {
        PDL_LOGE("BME280 contains an invalid pressure calibration value");
        return fail(Status::invalid_data);
    }

    status = configure(config, timeout_ms);
    if (isError(status))
        return fail(status);

    PDL_LOGI("BME280 initialized, chip ID=0x%02X", static_cast<unsigned int>(chip_id));
    return Status::ok;
}

Status Bme280::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    const Status sleep_status = writeRegister(
        reg::control,
        static_cast<std::uint8_t>(Bme280Mode::sleep),
        100U);
    const Status transport_status = device_.deinitialize();
    if (isError(transport_status))
    {
        PDL_LOGE(
            "BME280 transport deinitialization failed: %s",
            statusName(transport_status));
        return transport_status;
    }

    initialized_ = false;
    config_ = {};
    calibration_ = {};
    t_fine_ = 0;
    if (isError(sleep_status))
        return sleep_status;

    PDL_LOGI("BME280 deinitialized");
    return Status::ok;
}

bool Bme280::isInitialized() const noexcept
{
    return initialized_;
}

Status Bme280::configure(const Bme280Config &config, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidConfig(config))
        return Status::invalid_argument;

    const std::uint8_t humidity = static_cast<std::uint8_t>(
        config.humidity_oversampling);
    const std::uint8_t configuration = static_cast<std::uint8_t>(
        (static_cast<std::uint8_t>(config.standby) << 5U) |
        (static_cast<std::uint8_t>(config.filter) << 2U));
    const std::uint8_t measurement = static_cast<std::uint8_t>(
        (static_cast<std::uint8_t>(config.temperature_oversampling) << 5U) |
        (static_cast<std::uint8_t>(config.pressure_oversampling) << 2U) |
        static_cast<std::uint8_t>(config.mode));

    // BME280 latches CTRL_HUM when CTRL_MEAS is written, so CTRL_HUM must be
    // written before the measurement register.
    Status status = writeRegister(reg::control_humidity, humidity, timeout_ms);
    if (isError(status))
        return status;
    status = writeRegister(reg::config, configuration, timeout_ms);
    if (isError(status))
        return status;
    status = writeRegister(reg::control, measurement, timeout_ms);
    if (isOk(status))
        config_ = config;
    return status;
}

Status Bme280::takeForcedMeasurement(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (config_.mode != Bme280Mode::forced)
        return Status::ok;

    Status status = writeRegister(
        reg::control,
        static_cast<std::uint8_t>(
            (static_cast<std::uint8_t>(config_.temperature_oversampling) << 5U) |
            (static_cast<std::uint8_t>(config_.pressure_oversampling) << 2U) |
            static_cast<std::uint8_t>(Bme280Mode::forced)),
        timeout_ms);
    if (isError(status))
        return status;

    for (std::uint32_t elapsed = 0U; elapsed < timeout_ms; ++elapsed)
    {
        std::uint8_t state{};
        status = readRegister(reg::status, state, timeout_ms);
        if (isError(status))
            return status;
        if ((state & reg::status_measuring) == 0U)
            return Status::ok;
        delay_.delayMilliseconds(pollIntervalMs);
    }
    return Status::timeout;
}

Status Bme280::readTemperatureC(
    float &temperature_c,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t data[3]{};
    Status status = readRegisters(
        reg::pressure_data + 3U,
        data,
        sizeof(data),
        timeout_ms);
    if (isError(status))
        return status;

    float value{};
    status = compensateTemperature(
        (static_cast<std::uint32_t>(data[0]) << 12U) |
            (static_cast<std::uint32_t>(data[1]) << 4U) |
            (static_cast<std::uint32_t>(data[2]) >> 4U),
        value);
    if (isOk(status))
        temperature_c = value;
    return status;
}

Status Bme280::readPressurePa(float &pressure_pa, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    RawMeasurement raw{};
    Status status = readRawMeasurement(raw, timeout_ms);
    if (isError(status))
        return status;
    float temperature{};
    status = compensateTemperature(raw.temperature, temperature);
    if (isError(status))
        return status;
    float value{};
    status = compensatePressure(raw.pressure, value);
    if (isOk(status))
        pressure_pa = value;
    return status;
}

Status Bme280::readHumidityPercent(
    float &humidity_percent,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    RawMeasurement raw{};
    Status status = readRawMeasurement(raw, timeout_ms);
    if (isError(status))
        return status;
    float temperature{};
    status = compensateTemperature(raw.temperature, temperature);
    if (isError(status))
        return status;
    float value{};
    status = compensateHumidity(raw.humidity, value);
    if (isOk(status))
        humidity_percent = value;
    return status;
}

Status Bme280::readMeasurement(
    Bme280Measurement &measurement,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    RawMeasurement raw{};
    Status status = readRawMeasurement(raw, timeout_ms);
    if (isError(status))
        return status;

    Bme280Measurement value{};
    status = compensateTemperature(raw.temperature, value.temperature_c);
    if (isError(status))
        return status;
    status = compensatePressure(raw.pressure, value.pressure_pa);
    if (isError(status))
        return status;
    status = compensateHumidity(raw.humidity, value.humidity_percent);
    if (isError(status))
        return status;

    measurement = value;
    return Status::ok;
}

Status Bme280::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status Bme280::readRegister(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t result{};
    const Status status = device_.writeRead(
        &address,
        sizeof(address),
        &result,
        sizeof(result),
        timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Bme280::readRegisters(
    std::uint8_t address,
    std::uint8_t *data,
    std::size_t size,
    std::uint32_t timeout_ms) const
{
    if (data == nullptr || size == 0U)
        return Status::invalid_argument;
    return device_.writeRead(&address, sizeof(address), data, size, timeout_ms);
}

Status Bme280::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Bme280::readCalibration(std::uint32_t timeout_ms)
{
    std::uint8_t temperature_pressure[24]{};
    Status status = readRegisters(
        reg::dig_t1,
        temperature_pressure,
        sizeof(temperature_pressure),
        timeout_ms);
    if (isError(status))
        return status;

    std::uint8_t humidity_1{};
    status = readRegisters(
        reg::dig_h1,
        &humidity_1,
        sizeof(humidity_1),
        timeout_ms);
    if (isError(status))
        return status;

    std::uint8_t humidity[7]{};
    status = readRegisters(
        reg::dig_h2,
        humidity,
        sizeof(humidity),
        timeout_ms);
    if (isError(status))
        return status;

    Calibration value{};
    value.dig_T1 = decodeLe16(&temperature_pressure[0]);
    value.dig_T2 = decodeSignedLe16(&temperature_pressure[2]);
    value.dig_T3 = decodeSignedLe16(&temperature_pressure[4]);
    value.dig_P1 = decodeLe16(&temperature_pressure[6]);
    value.dig_P2 = decodeSignedLe16(&temperature_pressure[8]);
    value.dig_P3 = decodeSignedLe16(&temperature_pressure[10]);
    value.dig_P4 = decodeSignedLe16(&temperature_pressure[12]);
    value.dig_P5 = decodeSignedLe16(&temperature_pressure[14]);
    value.dig_P6 = decodeSignedLe16(&temperature_pressure[16]);
    value.dig_P7 = decodeSignedLe16(&temperature_pressure[18]);
    value.dig_P8 = decodeSignedLe16(&temperature_pressure[20]);
    value.dig_P9 = decodeSignedLe16(&temperature_pressure[22]);
    value.dig_H1 = humidity_1;
    value.dig_H2 = decodeSignedLe16(&humidity[0]);
    value.dig_H3 = humidity[2];
    value.dig_H4 = decodeSigned12(
        static_cast<std::uint16_t>(humidity[3] << 4U) |
        static_cast<std::uint16_t>(humidity[4] & 0x0FU));
    value.dig_H5 = decodeSigned12(
        static_cast<std::uint16_t>(humidity[5] << 4U) |
        static_cast<std::uint16_t>(humidity[4] >> 4U));
    value.dig_H6 = static_cast<std::int8_t>(humidity[6]);
    calibration_ = value;
    return Status::ok;
}

Status Bme280::waitForCalibration(std::uint32_t timeout_ms)
{
    for (std::uint32_t elapsed = 0U; elapsed < timeout_ms; ++elapsed)
    {
        std::uint8_t state{};
        const Status status = readRegister(reg::status, state, timeout_ms);
        if (isError(status))
            return status;
        if ((state & reg::status_im_update) == 0U)
            return Status::ok;
        delay_.delayMilliseconds(pollIntervalMs);
    }
    return Status::timeout;
}

Status Bme280::readRawMeasurement(
    RawMeasurement &raw,
    std::uint32_t timeout_ms) const
{
    std::uint8_t data[8]{};
    const Status status = readRegisters(
        reg::pressure_data,
        data,
        sizeof(data),
        timeout_ms);
    if (isError(status))
        return status;

    RawMeasurement value{};
    value.pressure = (static_cast<std::uint32_t>(data[0]) << 12U) |
                     (static_cast<std::uint32_t>(data[1]) << 4U) |
                     (static_cast<std::uint32_t>(data[2]) >> 4U);
    value.temperature = (static_cast<std::uint32_t>(data[3]) << 12U) |
                        (static_cast<std::uint32_t>(data[4]) << 4U) |
                        (static_cast<std::uint32_t>(data[5]) >> 4U);
    value.humidity = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(data[6]) << 8U) | data[7]);
    raw = value;
    return Status::ok;
}

Status Bme280::compensateTemperature(
    std::uint32_t adc_temperature,
    float &temperature_c) const
{
    const std::int64_t adc = static_cast<std::int64_t>(adc_temperature);
    const std::int64_t var1 =
        (((adc >> 3) - (static_cast<std::int64_t>(calibration_.dig_T1) * 2)) *
         static_cast<std::int64_t>(calibration_.dig_T2)) >>
        11;
    const std::int64_t delta =
        (adc >> 4) - static_cast<std::int64_t>(calibration_.dig_T1);
    const std::int64_t var2 =
        (((delta * delta) >> 12) * static_cast<std::int64_t>(calibration_.dig_T3)) >>
        14;
    const std::int64_t fine = var1 + var2;
    t_fine_ = static_cast<std::int32_t>(fine);
    temperature_c = static_cast<float>((fine * 5 + 128) >> 8) / 100.0F;
    return Status::ok;
}

Status Bme280::compensatePressure(
    std::uint32_t adc_pressure,
    float &pressure_pa) const
{
    if (calibration_.dig_P1 == 0U)
        return Status::invalid_data;

    const std::int64_t adc = static_cast<std::int64_t>(adc_pressure);
    std::int64_t var1 = static_cast<std::int64_t>(t_fine_) - 128000;
    std::int64_t var2 = var1 * var1 * calibration_.dig_P6;
    var2 += (var1 * calibration_.dig_P5) * 131072LL;
    var2 += static_cast<std::int64_t>(calibration_.dig_P4) * 34359738368LL;
    var1 = ((var1 * var1 * calibration_.dig_P3) / 256LL) +
           ((var1 * calibration_.dig_P2) * 4096LL);
    var1 = ((140737488355328LL + var1) * calibration_.dig_P1) / 8589934592LL;
    if (var1 == 0)
        return Status::invalid_data;

    std::int64_t pressure = 1048576LL - adc;
    pressure = (((pressure * 2147483648LL) - var2) * 3125LL) / var1;
    var1 = (static_cast<std::int64_t>(calibration_.dig_P9) *
            (pressure / 8192LL) * (pressure / 8192LL)) /
           33554432LL;
    var2 = (static_cast<std::int64_t>(calibration_.dig_P8) * pressure) / 524288LL;
    pressure = ((pressure + var1 + var2) / 256LL) +
               (static_cast<std::int64_t>(calibration_.dig_P7) * 16LL);
    pressure_pa = static_cast<float>(pressure) / 256.0F;
    return Status::ok;
}

Status Bme280::compensateHumidity(
    std::uint16_t adc_humidity,
    float &humidity_percent) const
{
    const std::int64_t var1 = static_cast<std::int64_t>(t_fine_) - 76800LL;
    const std::int64_t var2 = static_cast<std::int64_t>(adc_humidity) * 16384LL;
    const std::int64_t var3 = static_cast<std::int64_t>(calibration_.dig_H4) * 1048576LL;
    const std::int64_t var4 = static_cast<std::int64_t>(calibration_.dig_H5) * var1;
    const std::int64_t var5 = ((var2 - var3 - var4) + 16384LL) / 32768LL;
    const std::int64_t var6 = (var1 * calibration_.dig_H6) / 1024LL;
    const std::int64_t var7 = (var1 * calibration_.dig_H3) / 2048LL;
    const std::int64_t var8 = ((var6 * (var7 + 32768LL)) / 1024LL) + 2097152LL;
    const std::int64_t var9 =
        (var8 * calibration_.dig_H2 + 8192LL) / 16384LL;
    const std::int64_t var10 = var5 * var9;
    const std::int64_t var11 = ((var10 / 32768LL) * (var10 / 32768LL)) / 128LL;
    std::int64_t humidity = var10 - (var11 * calibration_.dig_H1) / 16LL;
    if (humidity < 0)
        humidity = 0;
    else if (humidity > 419430400LL)
        humidity = 419430400LL;

    humidity_percent = static_cast<float>(humidity) / 4194304.0F;
    return Status::ok;
}
}
