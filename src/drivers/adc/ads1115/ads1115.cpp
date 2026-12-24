#include <pdl/drivers/adc/ads1115/ads1115.hpp>

#include <cmath>

#include <pdl/core/log.hpp>

#include "ads1115_registers.hpp"

namespace
{
namespace reg = pdl::adc::ads1115_registers;
using pdl::adc::Ads1115ComparatorMode;
using pdl::adc::Ads1115ComparatorPolarity;
using pdl::adc::Ads1115ComparatorQueue;
using pdl::adc::Ads1115Config;
using pdl::adc::Ads1115DataRate;
using pdl::adc::Ads1115Input;
using pdl::adc::Ads1115Range;

bool isValidInput(Ads1115Input input) noexcept
{
    return static_cast<std::uint8_t>(input) <= 0x07U;
}

bool isValidRange(Ads1115Range range) noexcept
{
    return static_cast<std::uint8_t>(range) <= 0x05U;
}

bool isValidDataRate(Ads1115DataRate rate) noexcept
{
    return static_cast<std::uint8_t>(rate) <= 0x07U;
}

bool isValidComparatorMode(Ads1115ComparatorMode mode) noexcept
{
    return static_cast<std::uint8_t>(mode) <= 0x01U;
}

bool isValidComparatorPolarity(Ads1115ComparatorPolarity polarity) noexcept
{
    return static_cast<std::uint8_t>(polarity) <= 0x01U;
}

bool isValidComparatorQueue(Ads1115ComparatorQueue queue) noexcept
{
    return static_cast<std::uint8_t>(queue) <= 0x03U;
}

bool isValidConfig(const Ads1115Config &config) noexcept
{
    return isValidInput(config.input) &&
           isValidRange(config.range) &&
           isValidDataRate(config.data_rate) &&
           isValidComparatorMode(config.comparator.mode) &&
           isValidComparatorPolarity(config.comparator.polarity) &&
           isValidComparatorQueue(config.comparator.queue) &&
           (!config.comparator.enabled ||
            config.comparator.queue != Ads1115ComparatorQueue::disabled);
}

float fullScaleVoltage(Ads1115Range range) noexcept
{
    switch (range)
    {
    case Ads1115Range::fs_6v144:
        return 6.144F;
    case Ads1115Range::fs_4v096:
        return 4.096F;
    case Ads1115Range::fs_2v048:
        return 2.048F;
    case Ads1115Range::fs_1v024:
        return 1.024F;
    case Ads1115Range::fs_0v512:
        return 0.512F;
    case Ads1115Range::fs_0v256:
        return 0.256F;
    }
    return 0.0F;
}

std::uint32_t samplesPerSecond(Ads1115DataRate rate) noexcept
{
    switch (rate)
    {
    case Ads1115DataRate::sps_8:
        return 8U;
    case Ads1115DataRate::sps_16:
        return 16U;
    case Ads1115DataRate::sps_32:
        return 32U;
    case Ads1115DataRate::sps_64:
        return 64U;
    case Ads1115DataRate::sps_128:
        return 128U;
    case Ads1115DataRate::sps_250:
        return 250U;
    case Ads1115DataRate::sps_475:
        return 475U;
    case Ads1115DataRate::sps_860:
        return 860U;
    }
    return 0U;
}

std::uint32_t conversionTimeMs(Ads1115DataRate rate) noexcept
{
    const std::uint32_t sps = samplesPerSecond(rate);
    return sps == 0U ? 0U : (1000U + sps - 1U) / sps;
}
}

namespace pdl::adc
{
Ads1115::Ads1115(I2cDevice &device, Delay &delay) noexcept
    : device_(device), delay_(delay)
{
}

Status Ads1115::initialize(const Ads1115Config &config, std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0U || !isValidConfig(config))
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize ADS1115 transport: %s", statusName(status));
        return status;
    }

    initialized_ = true;
    const std::uint16_t config_word = encodeConfig(config);
    status = writeConfigWord(config_word, timeout_ms);
    if (isError(status))
    {
        PDL_LOGE("Failed to configure ADS1115: %s", statusName(status));
        const Status cleanup = device_.deinitialize();
        if (isError(cleanup))
            PDL_LOGE("Failed to clean up ADS1115 transport: %s", statusName(cleanup));
        initialized_ = false;
        return status;
    }

    (void)decodeConfig(config_word, config_);
    continuous_ = config_.continuous;
    PDL_LOGI("ADS1115 initialized without chip-ID validation (the device has no ID register)");
    return Status::ok;
}

Status Ads1115::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    Status operation = Status::ok;
    if (continuous_)
    {
        operation = stopContinuous(100U);
        if (isError(operation))
            PDL_LOGW("Failed to stop ADS1115 continuous conversion: %s", statusName(operation));
    }

    const Status transport = device_.deinitialize();
    if (isError(transport))
    {
        PDL_LOGE("Failed to deinitialize ADS1115 transport: %s", statusName(transport));
        return transport;
    }

    initialized_ = false;
    continuous_ = false;
    PDL_LOGI("ADS1115 deinitialized");
    return operation;
}

bool Ads1115::isInitialized() const noexcept
{
    return initialized_;
}

Status Ads1115::configure(const Ads1115Config &config, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidConfig(config))
        return Status::invalid_argument;

    const std::uint16_t config_word = encodeConfig(config);
    const Status status = writeConfigWord(config_word, timeout_ms);
    if (isOk(status))
    {
        (void)decodeConfig(config_word, config_);
        continuous_ = config_.continuous;
    }
    return status;
}

Status Ads1115::readConfiguration(Ads1115Config &config, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint16_t word{};
    const Status status = readConfigWord(word, timeout_ms);
    if (isError(status))
        return status;

    Ads1115Config decoded{};
    const Status decode_status = decodeConfig(word, decoded);
    if (isError(decode_status))
        return decode_status;
    config = decoded;
    config_ = decoded;
    continuous_ = decoded.continuous;
    return Status::ok;
}

Status Ads1115::setInput(Ads1115Input input, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidInput(input))
        return Status::invalid_argument;
    const Status status = updateConfig(
        reg::config_mux_mask,
        static_cast<std::uint16_t>(input) << 12U,
        timeout_ms);
    if (isOk(status))
        config_.input = input;
    return status;
}

Status Ads1115::getInput(Ads1115Input &input, std::uint32_t timeout_ms)
{
    Ads1115Config config{};
    const Status status = readConfiguration(config, timeout_ms);
    if (isOk(status))
        input = config.input;
    return status;
}

Status Ads1115::setRange(Ads1115Range range, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidRange(range))
        return Status::invalid_argument;
    const Status status = updateConfig(
        reg::config_pga_mask,
        static_cast<std::uint16_t>(range) << 9U,
        timeout_ms);
    if (isOk(status))
        config_.range = range;
    return status;
}

Status Ads1115::getRange(Ads1115Range &range, std::uint32_t timeout_ms)
{
    Ads1115Config config{};
    const Status status = readConfiguration(config, timeout_ms);
    if (isOk(status))
        range = config.range;
    return status;
}

Status Ads1115::setDataRate(Ads1115DataRate rate, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidDataRate(rate))
        return Status::invalid_argument;
    const Status status = updateConfig(
        reg::config_data_rate_mask,
        static_cast<std::uint16_t>(rate) << 5U,
        timeout_ms);
    if (isOk(status))
        config_.data_rate = rate;
    return status;
}

Status Ads1115::getDataRate(Ads1115DataRate &rate, std::uint32_t timeout_ms)
{
    Ads1115Config config{};
    const Status status = readConfiguration(config, timeout_ms);
    if (isOk(status))
        rate = config.data_rate;
    return status;
}

Status Ads1115::startContinuous(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    const Status status = updateConfig(
        reg::config_mode | reg::config_os,
        0U,
        timeout_ms);
    if (isOk(status))
    {
        config_.continuous = true;
        continuous_ = true;
    }
    return status;
}

Status Ads1115::stopContinuous(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    const Status status = updateConfig(
        reg::config_mode | reg::config_os,
        reg::config_mode | reg::config_os,
        timeout_ms);
    if (isOk(status))
    {
        config_.continuous = false;
        continuous_ = false;
    }
    return status;
}

Status Ads1115::readSingle(
    Ads1115Measurement &measurement,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint16_t current_word{};
    Status status = readConfigWord(current_word, timeout_ms);
    if (isError(status))
        return status;

    Ads1115Config current_config{};
    status = decodeConfig(current_word, current_config);
    if (isError(status))
        return status;
    const std::uint16_t started_word = static_cast<std::uint16_t>(
        (current_word & static_cast<std::uint16_t>(~(reg::config_mode | reg::config_os))) |
        reg::config_mode | reg::config_os);
    status = writeConfigWord(started_word, timeout_ms);
    if (isError(status))
        return status;
    current_config.continuous = false;
    config_ = current_config;
    continuous_ = false;

    const std::uint32_t conversion_ms = conversionTimeMs(config_.data_rate);
    if (conversion_ms == 0U)
        return Status::invalid_data;
    if (conversion_ms > timeout_ms)
    {
        delay_.delayMilliseconds(timeout_ms);
        return Status::timeout;
    }
    delay_.delayMilliseconds(conversion_ms);
    std::uint32_t elapsed_ms = conversion_ms;

    while (true)
    {
        std::uint16_t completed_word{};
        status = readConfigWord(completed_word, timeout_ms);
        if (isError(status))
            return status;
        if ((completed_word & reg::config_os) != 0U)
            break;
        if (elapsed_ms >= timeout_ms)
            return Status::timeout;
        delay_.delayMilliseconds(1U);
        ++elapsed_ms;
    }

    std::uint16_t raw_word{};
    status = readRegister(reg::conversion, raw_word, timeout_ms);
    if (isError(status))
        return status;
    const std::int16_t raw = static_cast<std::int16_t>(raw_word);
    float voltage{};
    status = rawToVoltage(raw, voltage);
    if (isError(status))
        return status;
    measurement.raw = raw;
    measurement.voltage_v = voltage;
    return Status::ok;
}

Status Ads1115::readContinuous(
    Ads1115Measurement &measurement,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!continuous_)
        return Status::invalid_argument;

    std::uint16_t raw_word{};
    const Status status = readRegister(reg::conversion, raw_word, timeout_ms);
    if (isError(status))
        return status;
    const std::int16_t raw = static_cast<std::int16_t>(raw_word);
    float voltage{};
    const Status convert_status = rawToVoltage(raw, voltage);
    if (isError(convert_status))
        return convert_status;
    measurement.raw = raw;
    measurement.voltage_v = voltage;
    return Status::ok;
}

Status Ads1115::setComparatorEnabled(bool enabled, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint16_t current_word{};
    Status status = readConfigWord(current_word, timeout_ms);
    if (isError(status))
        return status;
    Ads1115Config current_config{};
    status = decodeConfig(current_word, current_config);
    if (isError(status))
        return status;
    if (enabled && current_config.comparator.queue == Ads1115ComparatorQueue::disabled)
        return Status::invalid_argument;
    const std::uint16_t value = enabled
        ? static_cast<std::uint16_t>(current_config.comparator.queue)
        : static_cast<std::uint16_t>(Ads1115ComparatorQueue::disabled);
    status = updateConfig(reg::config_comp_queue_mask, value, timeout_ms);
    if (isOk(status))
    {
        current_config.comparator.enabled = enabled;
        if (!enabled)
            current_config.comparator.queue = Ads1115ComparatorQueue::disabled;
        config_ = current_config;
        continuous_ = current_config.continuous;
    }
    return status;
}

Status Ads1115::setComparatorMode(
    Ads1115ComparatorMode mode,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidComparatorMode(mode))
        return Status::invalid_argument;
    const Status status = updateConfig(
        reg::config_comp_mode,
        static_cast<std::uint16_t>(mode) << 4U,
        timeout_ms);
    if (isOk(status))
        config_.comparator.mode = mode;
    return status;
}

Status Ads1115::setComparatorPolarity(
    Ads1115ComparatorPolarity polarity,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidComparatorPolarity(polarity))
        return Status::invalid_argument;
    const Status status = updateConfig(
        reg::config_comp_pol,
        static_cast<std::uint16_t>(polarity) << 3U,
        timeout_ms);
    if (isOk(status))
        config_.comparator.polarity = polarity;
    return status;
}

Status Ads1115::setComparatorLatched(bool latched, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    const Status status = updateConfig(
        reg::config_comp_latch,
        latched ? reg::config_comp_latch : 0U,
        timeout_ms);
    if (isOk(status))
        config_.comparator.latched = latched;
    return status;
}

Status Ads1115::setComparatorQueue(
    Ads1115ComparatorQueue queue,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidComparatorQueue(queue))
        return Status::invalid_argument;
    const Status status = updateConfig(
        reg::config_comp_queue_mask,
        static_cast<std::uint16_t>(queue),
        timeout_ms);
    if (isOk(status))
    {
        config_.comparator.queue = queue;
        config_.comparator.enabled = queue != Ads1115ComparatorQueue::disabled;
    }
    return status;
}

Status Ads1115::getComparator(
    Ads1115ComparatorConfig &comparator,
    std::uint32_t timeout_ms)
{
    Ads1115Config config{};
    const Status status = readConfiguration(config, timeout_ms);
    if (isOk(status))
        comparator = config.comparator;
    return status;
}

Status Ads1115::setComparatorThresholds(
    std::int16_t low,
    std::int16_t high,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    Status status = writeRegister(
        reg::high_threshold,
        static_cast<std::uint16_t>(high),
        timeout_ms);
    if (isError(status))
        return status;
    status = writeRegister(
        reg::low_threshold,
        static_cast<std::uint16_t>(low),
        timeout_ms);
    return status;
}

Status Ads1115::getComparatorThresholds(
    std::int16_t &low,
    std::int16_t &high,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint16_t high_word{};
    std::uint16_t low_word{};
    Status status = readRegister(reg::high_threshold, high_word, timeout_ms);
    if (isError(status))
        return status;
    status = readRegister(reg::low_threshold, low_word, timeout_ms);
    if (isError(status))
        return status;
    high = static_cast<std::int16_t>(high_word);
    low = static_cast<std::int16_t>(low_word);
    return Status::ok;
}

Status Ads1115::rawToVoltage(std::int16_t raw, float &voltage_v) const noexcept
{
    const float full_scale = fullScaleVoltage(config_.range);
    if (full_scale <= 0.0F)
        return Status::invalid_data;
    voltage_v = static_cast<float>(raw) * full_scale / 32768.0F;
    return Status::ok;
}

Status Ads1115::voltageToRaw(float voltage_v, std::int16_t &raw) const noexcept
{
    const float full_scale = fullScaleVoltage(config_.range);
    if (full_scale <= 0.0F || !std::isfinite(voltage_v) ||
        voltage_v < -full_scale || voltage_v > full_scale)
        return Status::invalid_argument;

    const float scaled = voltage_v * 32768.0F / full_scale;
    long value = std::lround(scaled);
    if (value > 32767L)
        value = 32767L;
    if (value < -32768L)
        value = -32768L;
    raw = static_cast<std::int16_t>(value);
    return Status::ok;
}

Status Ads1115::readRawRegister(
    std::uint8_t register_address,
    std::uint16_t &value,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (register_address > reg::high_threshold)
        return Status::invalid_argument;
    std::uint16_t local{};
    const Status status = readRegister(register_address, local, timeout_ms);
    if (isError(status))
        return status;
    if (register_address == reg::config)
    {
        Ads1115Config decoded{};
        const Status decode_status = decodeConfig(local, decoded);
        if (isError(decode_status))
            return decode_status;
        config_ = decoded;
        continuous_ = decoded.continuous;
    }
    value = local;
    return Status::ok;
}

Status Ads1115::writeRawRegister(
    std::uint8_t register_address,
    std::uint16_t value,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (register_address > reg::high_threshold)
        return Status::invalid_argument;
    const Status status = writeRegister(register_address, value, timeout_ms);
    if (isError(status) || register_address != reg::config)
        return status;
    Ads1115Config decoded{};
    const Status decode_status = decodeConfig(value, decoded);
    if (isError(decode_status))
        return decode_status;
    config_ = decoded;
    continuous_ = decoded.continuous;
    return Status::ok;
}

Status Ads1115::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status Ads1115::readRegister(
    std::uint8_t register_address,
    std::uint16_t &value,
    std::uint32_t timeout_ms) const
{
    if (register_address > reg::high_threshold || timeout_ms == 0U)
        return Status::invalid_argument;
    std::uint8_t data[2]{};
    const Status status = device_.writeRead(
        &register_address, sizeof(register_address), data, sizeof(data), timeout_ms);
    if (isError(status))
        return status;
    value = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(data[0]) << 8U) | data[1]);
    return Status::ok;
}

Status Ads1115::writeRegister(
    std::uint8_t register_address,
    std::uint16_t value,
    std::uint32_t timeout_ms) const
{
    if (register_address > reg::high_threshold || timeout_ms == 0U)
        return Status::invalid_argument;
    const std::uint8_t data[] = {
        register_address,
        static_cast<std::uint8_t>(value >> 8U),
        static_cast<std::uint8_t>(value & 0xFFU),
    };
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Ads1115::readConfigWord(std::uint16_t &value, std::uint32_t timeout_ms) const
{
    return readRegister(reg::config, value, timeout_ms);
}

Status Ads1115::writeConfigWord(std::uint16_t value, std::uint32_t timeout_ms) const
{
    return writeRegister(reg::config, value, timeout_ms);
}

Status Ads1115::updateConfig(
    std::uint16_t mask,
    std::uint16_t value,
    std::uint32_t timeout_ms)
{
    std::uint16_t previous{};
    Status status = readConfigWord(previous, timeout_ms);
    if (isError(status))
        return status;
    const std::uint16_t updated = static_cast<std::uint16_t>(
        (previous & static_cast<std::uint16_t>(~mask)) | (value & mask));
    if (updated == previous)
    {
        Ads1115Config decoded{};
        const Status decode_status = decodeConfig(previous, decoded);
        if (isError(decode_status))
            return decode_status;
        config_ = decoded;
        continuous_ = decoded.continuous;
        return Status::ok;
    }

    status = writeConfigWord(updated, timeout_ms);
    if (isOk(status))
    {
        Ads1115Config decoded{};
        const Status decode_status = decodeConfig(updated, decoded);
        if (isError(decode_status))
            return decode_status;
        config_ = decoded;
        continuous_ = decoded.continuous;
    }
    return status;
}

Status Ads1115::decodeConfig(
    std::uint16_t word,
    Ads1115Config &config) const noexcept
{
    const std::uint8_t input = static_cast<std::uint8_t>((word >> 12U) & 0x07U);
    const std::uint8_t range = static_cast<std::uint8_t>((word >> 9U) & 0x07U);
    const std::uint8_t rate = static_cast<std::uint8_t>((word >> 5U) & 0x07U);
    if (range > static_cast<std::uint8_t>(Ads1115Range::fs_0v256))
        return Status::invalid_data;

    config.input = static_cast<Ads1115Input>(input);
    config.range = static_cast<Ads1115Range>(range);
    config.data_rate = static_cast<Ads1115DataRate>(rate);
    config.continuous = (word & reg::config_mode) == 0U;
    config.comparator.mode = (word & reg::config_comp_mode) != 0U
        ? Ads1115ComparatorMode::window
        : Ads1115ComparatorMode::traditional;
    config.comparator.polarity = (word & reg::config_comp_pol) != 0U
        ? Ads1115ComparatorPolarity::active_high
        : Ads1115ComparatorPolarity::active_low;
    config.comparator.latched = (word & reg::config_comp_latch) != 0U;
    config.comparator.queue = static_cast<Ads1115ComparatorQueue>(
        word & reg::config_comp_queue_mask);
    config.comparator.enabled =
        config.comparator.queue != Ads1115ComparatorQueue::disabled;
    return Status::ok;
}

std::uint16_t Ads1115::encodeConfig(const Ads1115Config &config) const noexcept
{
    std::uint16_t word = reg::config_os;
    word |= static_cast<std::uint16_t>(config.input) << 12U;
    word |= static_cast<std::uint16_t>(config.range) << 9U;
    if (!config.continuous)
        word |= reg::config_mode;
    word |= static_cast<std::uint16_t>(config.data_rate) << 5U;
    if (config.comparator.mode == Ads1115ComparatorMode::window)
        word |= reg::config_comp_mode;
    if (config.comparator.polarity == Ads1115ComparatorPolarity::active_high)
        word |= reg::config_comp_pol;
    if (config.comparator.latched)
        word |= reg::config_comp_latch;
    const auto queue = config.comparator.enabled
        ? config.comparator.queue
        : Ads1115ComparatorQueue::disabled;
    word |= static_cast<std::uint16_t>(queue);
    if (config.continuous)
        word = static_cast<std::uint16_t>(word & ~reg::config_os);
    return word;
}
}
