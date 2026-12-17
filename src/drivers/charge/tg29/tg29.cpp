#include <pdl/drivers/charge/tg29/tg29.hpp>

#include <array>

#include <pdl/core/log.hpp>
#include "tg29_registers.hpp"

namespace pdl::charge
{
namespace
{
namespace reg = tg29_registers;

constexpr std::uint8_t kFaultMask = 0x3FU;
constexpr std::uint64_t kIrqMask = 0xFFFFFFFFFFULL;
constexpr std::array<std::uint8_t, 5> kIrqEnableMasks{0xDFU, 0xFFU, 0xFFU, 0xDFU, 0x60U};
constexpr std::array<std::uint8_t, 5> kIrqStatusMasks{0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x60U};

bool isValidDcdc(Tg29Dcdc dcdc) noexcept
{
    return static_cast<std::uint8_t>(dcdc) <= 2U;
}

bool isValidLdo(Tg29Ldo ldo) noexcept
{
    return static_cast<std::uint8_t>(ldo) <= 12U;
}

std::uint8_t dcdcVoltageRegister(Tg29Dcdc dcdc) noexcept
{
    return static_cast<std::uint8_t>(reg::dcdc1_voltage + static_cast<std::uint8_t>(dcdc));
}

bool encodeDcdcVoltage(Tg29Dcdc dcdc, std::uint16_t millivolts, std::uint8_t &code) noexcept
{
    const auto quantize = [millivolts](std::uint16_t base, std::uint16_t step,
                                       std::uint16_t maximum, std::uint8_t &result) {
        if (millivolts < base)
            return false;
        const std::uint16_t limited = millivolts > maximum ? maximum : millivolts;
        result = static_cast<std::uint8_t>((limited - base) / step);
        return true;
    };

    if (!isValidDcdc(dcdc))
        return false;

    if (millivolts <= 1200U)
        return quantize(500U, 10U, 1200U, code);

    if (millivolts < 1220U)
    {
        code = 70U;
        return true;
    }

    if (dcdc == Tg29Dcdc::dcdc2 && millivolts >= 1600U)
    {
        const std::uint16_t limited = millivolts > 3400U ? 3400U : millivolts;
        code = static_cast<std::uint8_t>(71U + ((limited - 1600U) / 100U));
        return true;
    }

    const std::uint16_t maximum = dcdc == Tg29Dcdc::dcdc3 ? 1840U : 1540U;
    if (millivolts > maximum)
        millivolts = maximum;
    code = static_cast<std::uint8_t>(71U + ((millivolts - 1220U) / 20U));
    return true;
}

std::uint8_t ldoVoltageRegister(Tg29Ldo ldo) noexcept
{
    const auto index = static_cast<std::uint8_t>(ldo);
    return index == 12U ? reg::cpu_sldo_voltage
                        : static_cast<std::uint8_t>(reg::ldo_voltage0 + index);
}

std::uint8_t ldoEnableRegister(Tg29Ldo ldo) noexcept
{
    return static_cast<std::uint8_t>(ldo) >= 8U ? reg::ldo_enable1 : reg::ldo_enable0;
}

std::uint8_t ldoEnableMask(Tg29Ldo ldo) noexcept
{
    const auto index = static_cast<std::uint8_t>(ldo);
    if (index >= 8U)
        return static_cast<std::uint8_t>(1U << (index - 8U));
    return static_cast<std::uint8_t>(1U << index);
}

} // namespace

bool isBatteryCharging(const Tg29PowerStatus &status) noexcept
{
    if (!status.vbus_good ||
        status.battery_current_direction != Tg29BatteryCurrentDirection::charging)
        return false;

    return status.charge_state == Tg29ChargeState::trickle ||
           status.charge_state == Tg29ChargeState::precharge ||
           status.charge_state == Tg29ChargeState::constant_current ||
           status.charge_state == Tg29ChargeState::constant_voltage;
}

Tg29::Tg29(I2cDevice &device) noexcept : device_(device) {}

Status Tg29::initialize()
{
    if (initialized_)
        return Status::already_initialized;

    PDL_LOGI("Initializing TG29");
    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize TG29 transport: %s", statusName(status));
        return status;
    }

    // TG29 has no documented chip-ID register. A status read is only a bus
    // probe and must not be treated as identity validation.
    std::uint8_t probe{};
    status = readRegister(reg::status0, probe, 100U);
    if (isError(status))
    {
        PDL_LOGE("TG29 status probe failed: %s", statusName(status));
        device_.deinitialize();
        return status;
    }

    initialized_ = true;
    PDL_LOGI("TG29 initialized (no documented identity register)");
    return Status::ok;
}

Status Tg29::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    const Status status = device_.deinitialize();
    if (isOk(status))
    {
        initialized_ = false;
        PDL_LOGI("TG29 deinitialized");
    }
    else
        PDL_LOGE("Failed to deinitialize TG29: %s", statusName(status));
    return status;
}

bool Tg29::isInitialized() const noexcept { return initialized_; }

Status Tg29::setChargerEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::module_enable1, reg::module1_charger,
                                                         enabled ? reg::module1_charger : 0U, timeout_ms);
}

Status Tg29::readChargerEnabled(bool &enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    if (isError(status))
        return status;
    std::uint8_t value{};
    const Status result = readRegister(reg::module_enable1, value, timeout_ms);
    if (isOk(result))
        enabled = (value & reg::module1_charger) != 0U;
    return result;
}

Status Tg29::setFuelGaugeEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::module_enable0, reg::module0_gauge,
                                                         enabled ? reg::module0_gauge : 0U, timeout_ms);
}

Status Tg29::setBatteryDetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::battery_detect, 0x01U,
                                                         enabled ? 0x01U : 0U, timeout_ms);
}

Status Tg29::setBc12DetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::module_enable0, reg::module0_bc12,
                                                         enabled ? reg::module0_bc12 : 0U, timeout_ms);
}

Status Tg29::setTypeCDetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::module_enable0, reg::module0_typec,
                                                         enabled ? reg::module0_typec : 0U, timeout_ms);
}

Status Tg29::setChargeVoltageMv(std::uint16_t millivolts, std::uint32_t timeout_ms) const
{
    const std::array<std::uint16_t, 6> values{4000U, 4100U, 4200U, 4350U, 4400U, 5000U};
    if (millivolts < values.front() || millivolts > values.back())
        return Status::invalid_argument;
    std::uint8_t code = 0U;
    for (std::size_t i = 0; i < values.size(); ++i)
        if (values[i] <= millivolts)
            code = static_cast<std::uint8_t>(i);
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::charge_voltage, 0x07U, code, timeout_ms);
}

Status Tg29::setChargeCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms) const
{
    if (milliamps > 3008U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::fast_charge, 0x3FU,
                                                         static_cast<std::uint8_t>(milliamps / 64U), timeout_ms);
}

Status Tg29::setPrechargeCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms) const
{
    if (milliamps > 960U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::precharge, 0x0FU,
                                                         static_cast<std::uint8_t>(milliamps / 64U), timeout_ms);
}

Status Tg29::setTerminationCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms) const
{
    if (milliamps > 960U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::termination, 0x0FU,
                                                         static_cast<std::uint8_t>(milliamps / 64U), timeout_ms);
}

Status Tg29::setChargeTerminationEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::termination, 1U << 4U,
                                                         enabled ? (1U << 4U) : 0U, timeout_ms);
}

Status Tg29::setInputCurrentLimitMa(std::uint16_t milliamps, std::uint32_t timeout_ms) const
{
    // REG17's field table specifies 50 mA steps. Section 6.5.3.3 of the
    // supplied data sheet says 100 mA steps; the register encoding is used.
    if (milliamps < 100U || milliamps > 3250U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::iindpm, 0x3FU,
                                                         static_cast<std::uint8_t>((milliamps - 100U) / 50U), timeout_ms);
}

Status Tg29::setInputVoltageLimitMv(std::uint16_t millivolts, std::uint32_t timeout_ms) const
{
    if (millivolts < 3880U || millivolts > 5080U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::vindpm, 0x0FU,
                                                         static_cast<std::uint8_t>((millivolts - 3880U) / 80U), timeout_ms);
}

Status Tg29::setMinimumSystemVoltageMv(std::uint16_t millivolts, std::uint32_t timeout_ms) const
{
    if (millivolts < 3000U || millivolts > 3700U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::vsys_min, 0x07U,
                                                         static_cast<std::uint8_t>((millivolts - 3000U) / 100U), timeout_ms);
}

Status Tg29::setBoostEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::module_enable1, reg::module1_boost,
                                                         enabled ? reg::module1_boost : 0U, timeout_ms);
}

Status Tg29::setBoostVoltageMv(std::uint16_t millivolts, std::uint32_t timeout_ms) const
{
    if (millivolts < 4550U || millivolts > 5510U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::boost, 0xF0U,
                                                         static_cast<std::uint8_t>((millivolts - 4550U) / 64U) << 4U, timeout_ms);
}

Status Tg29::setGreenModeEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::low_power, 0x01U,
                                                         enabled ? 0x01U : 0U, timeout_ms);
}

Status Tg29::setDcdcEnabled(Tg29Dcdc dcdc, bool enabled, std::uint32_t timeout_ms) const
{
    if (!isValidDcdc(dcdc))
        return Status::invalid_argument;
    const std::uint8_t mask = static_cast<std::uint8_t>(1U << static_cast<std::uint8_t>(dcdc));
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::dcdc_enable, mask,
                                                         enabled ? mask : 0U, timeout_ms);
}

Status Tg29::setDcdcVoltageMv(Tg29Dcdc dcdc, std::uint16_t millivolts, std::uint32_t timeout_ms) const
{
    std::uint8_t code{};
    if (!encodeDcdcVoltage(dcdc, millivolts, code))
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(dcdcVoltageRegister(dcdc), 0x7FU, code, timeout_ms);
}

Status Tg29::setLdoEnabled(Tg29Ldo ldo, bool enabled, std::uint32_t timeout_ms) const
{
    if (!isValidLdo(ldo))
        return Status::invalid_argument;
    const std::uint8_t mask = ldoEnableMask(ldo);
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(ldoEnableRegister(ldo), mask,
                                                         enabled ? mask : 0U, timeout_ms);
}

Status Tg29::setLdoVoltageMv(Tg29Ldo ldo, std::uint16_t millivolts, std::uint32_t timeout_ms) const
{
    if (!isValidLdo(ldo))
        return Status::invalid_argument;
    const auto index = static_cast<std::uint8_t>(ldo);
    const std::uint16_t maximum = index == 12U ? 1400U : 3500U;
    const std::uint16_t step = index == 12U ? 50U : 100U;
    if (millivolts < 500U || millivolts > maximum)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(ldoVoltageRegister(ldo), 0x1FU,
                                                         static_cast<std::uint8_t>((millivolts - 500U) / step), timeout_ms);
}

Status Tg29::setGpo0(bool high, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::gpo, 0x01U, high ? 0x01U : 0U, timeout_ms);
}

Status Tg29::setGpo1(bool high, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::gpo, 0x10U, high ? 0x10U : 0U, timeout_ms);
}

Status Tg29::setChargeLedEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::module_enable1, reg::module1_chgled,
                                                         enabled ? reg::module1_chgled : 0U, timeout_ms);
}

Status Tg29::setChargeLedFunction(Tg29ChargeLedFunction function, std::uint32_t timeout_ms) const
{
    const auto value = static_cast<std::uint8_t>(function);
    if (value > 3U && value != 6U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::charge_led, 0x07U, value, timeout_ms);
}

Status Tg29::setChargeLedCfgState(Tg29ChargeLedCfgState state, std::uint32_t timeout_ms) const
{
    const auto value = static_cast<std::uint8_t>(state);
    if (value > 3U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::charge_led, 0x30U,
                                                         static_cast<std::uint8_t>(value << 4U), timeout_ms);
}

Status Tg29::setChargeLedBreathingEnabled(bool enabled, std::uint32_t timeout_ms) const
{
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : updateRegisterBits(reg::charge_led, 1U << 6U,
                                                         enabled ? (1U << 6U) : 0U, timeout_ms);
}

Status Tg29::readPowerStatus(Tg29PowerStatus &status, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint8_t raw[2]{};
    const Status result = readRegisters(reg::status0, raw, sizeof(raw), timeout_ms);
    if (isError(result))
        return result;

    Tg29PowerStatus value{};
    value.raw_status0 = raw[0];
    value.raw_status1 = raw[1];
    value.vbus_good = (raw[0] & reg::status0_vbus_good) != 0U;
    value.batfet_on = (raw[0] & reg::status0_batfet_on) != 0U;
    value.battery_present = (raw[0] & reg::status0_battery_present) != 0U;
    value.battery_active = (raw[0] & reg::status0_battery_active) != 0U;
    value.thermal_regulation = (raw[0] & reg::status0_thermal) != 0U;
    value.current_limited = (raw[0] & reg::status0_current_limit) != 0U;
    value.system_on = (raw[1] & (1U << 4U)) != 0U;
    value.input_voltage_limited = (raw[1] & (1U << 3U)) != 0U;
    const auto direction = static_cast<std::uint8_t>((raw[1] >> 5U) & 0x03U);
    value.battery_current_direction = direction <= 2U
                                          ? static_cast<Tg29BatteryCurrentDirection>(direction)
                                          : Tg29BatteryCurrentDirection::unknown;
    const auto charge_state = static_cast<std::uint8_t>(raw[1] & 0x07U);
    value.charge_state = charge_state <= 5U ? static_cast<Tg29ChargeState>(charge_state)
                                           : Tg29ChargeState::unknown;
    status = value;
    return Status::ok;
}

Status Tg29::readFaultStatus(Tg29FaultStatus &status, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint8_t raw{};
    const Status result = readRegister(reg::fault, raw, timeout_ms);
    if (isError(result))
        return result;
    Tg29FaultStatus value{};
    value.raw = raw;
    value.vbus_over_voltage = (raw & (1U << 5U)) != 0U;
    value.dcdc_over_voltage = (raw & (1U << 4U)) != 0U;
    value.vsys_over_voltage = (raw & (1U << 3U)) != 0U;
    value.battery_under_voltage = (raw & (1U << 2U)) != 0U;
    value.battery_over_temperature = (raw & (1U << 1U)) != 0U;
    value.battery_under_temperature = (raw & (1U << 0U)) != 0U;
    status = value;
    return Status::ok;
}

Status Tg29::clearFaults(std::uint8_t mask, std::uint32_t timeout_ms) const
{
    if ((mask & static_cast<std::uint8_t>(~kFaultMask)) != 0U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : writeRegister(reg::fault, mask, timeout_ms);
}

Status Tg29::readUsbChargerType(Tg29UsbChargerType &type, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint8_t raw{};
    const Status result = readRegister(reg::bc_detect, raw, timeout_ms);
    if (isError(result))
        return result;
    const auto code = static_cast<std::uint8_t>((raw >> 5U) & 0x07U);
    type = code <= 3U ? static_cast<Tg29UsbChargerType>(code) : Tg29UsbChargerType::unknown;
    return Status::ok;
}

Status Tg29::readBatteryPercentage(std::uint8_t &percent, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint8_t value{};
    const Status result = readRegister(reg::battery_percentage, value, timeout_ms);
    if (isError(result))
        return result;
    if (value > 100U)
        return Status::invalid_data;
    percent = value;
    return Status::ok;
}

Status Tg29::setAdcChannels(std::uint8_t channels, std::uint32_t timeout_ms) const
{
    if ((channels & static_cast<std::uint8_t>(~Tg29::adcAll)) != 0U)
        return Status::invalid_argument;
    const Status status = checkReady(timeout_ms);
    return isError(status) ? status : writeRegister(reg::adc_enable, channels, timeout_ms);
}

Status Tg29::readBatteryVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint16_t value{};
    const Status result = readAdc14(reg::battery_voltage, value, timeout_ms);
    if (isOk(result))
        millivolts = value;
    return result;
}

Status Tg29::readVbusVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint16_t value{};
    const Status result = readAdc14(reg::vbus_voltage, value, timeout_ms);
    if (isOk(result))
        millivolts = value;
    return result;
}

Status Tg29::readSystemVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint16_t value{};
    const Status result = readAdc14(reg::system_voltage, value, timeout_ms);
    if (isOk(result))
        millivolts = value;
    return result;
}

Status Tg29::readTsVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint16_t value{};
    const Status result = readSelectedAdc(0U, value, timeout_ms);
    if (isOk(result))
        millivolts = static_cast<std::uint16_t>(value / 2U);
    return result;
}

Status Tg29::readDieTemperatureC(float &degrees_celsius, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint16_t value{};
    const Status result = readSelectedAdc(1U, value, timeout_ms);
    if (isError(result))
        return result;
    degrees_celsius = (753.0F - static_cast<float>(value)) / 1.73F;
    return Status::ok;
}

Status Tg29::setInterruptsEnabled(std::uint64_t mask, std::uint32_t timeout_ms) const
{
    if ((mask & ~kIrqMask) != 0U)
        return Status::invalid_argument;
    return setInterruptRegisters(mask, reg::irq_enable0, timeout_ms);
}

Status Tg29::enableInterrupts(std::uint64_t mask, std::uint32_t timeout_ms) const
{
    if ((mask & ~kIrqMask) != 0U)
        return Status::invalid_argument;
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    for (std::uint8_t i = 0; i < 5U; ++i)
    {
        const auto bits = static_cast<std::uint8_t>((mask >> (8U * i)) & 0xFFU);
        if (bits == 0U)
            continue;
        const Status status = updateRegisterBits(static_cast<std::uint8_t>(reg::irq_enable0 + i),
                                                 static_cast<std::uint8_t>(bits & kIrqEnableMasks[i]),
                                                 static_cast<std::uint8_t>(bits & kIrqEnableMasks[i]), timeout_ms);
        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Tg29::disableInterrupts(std::uint64_t mask, std::uint32_t timeout_ms) const
{
    if ((mask & ~kIrqMask) != 0U)
        return Status::invalid_argument;
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    for (std::uint8_t i = 0; i < 5U; ++i)
    {
        const auto bits = static_cast<std::uint8_t>((mask >> (8U * i)) & 0xFFU);
        if (bits == 0U)
            continue;
        const Status status = updateRegisterBits(static_cast<std::uint8_t>(reg::irq_enable0 + i),
                                                 static_cast<std::uint8_t>(bits & kIrqEnableMasks[i]), 0U, timeout_ms);
        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Tg29::readInterruptStatus(std::uint64_t &status, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::uint64_t value{};
    for (std::uint8_t i = 0; i < 5U; ++i)
    {
        std::uint8_t byte{};
        const Status result = readRegister(static_cast<std::uint8_t>(reg::irq_status0 + i), byte, timeout_ms);
        if (isError(result))
            return result;
        value |= static_cast<std::uint64_t>(byte & kIrqStatusMasks[i]) << (8U * i);
    }
    status = value;
    return Status::ok;
}

Status Tg29::clearInterrupts(std::uint64_t mask, std::uint32_t timeout_ms) const
{
    if ((mask & ~kIrqMask) != 0U)
        return Status::invalid_argument;
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    for (std::uint8_t i = 0; i < 5U; ++i)
    {
        const auto bits = static_cast<std::uint8_t>((mask >> (8U * i)) & kIrqStatusMasks[i]);
        if (bits == 0U)
            continue;
        const Status result = writeRegister(static_cast<std::uint8_t>(reg::irq_status0 + i), bits, timeout_ms);
        if (isError(result))
            return result;
    }
    return Status::ok;
}

Status Tg29::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    return timeout_ms == 0U ? Status::invalid_argument : Status::ok;
}

Status Tg29::readRegister(std::uint8_t address, std::uint8_t &value, std::uint32_t timeout_ms) const
{
    return readRegisters(address, &value, 1U, timeout_ms);
}

Status Tg29::readRegisters(std::uint8_t address, std::uint8_t *data, std::size_t size,
                           std::uint32_t timeout_ms) const
{
    if (data == nullptr || size == 0U || timeout_ms == 0U)
        return Status::invalid_argument;
    return device_.writeRead(&address, sizeof(address), data, size, timeout_ms);
}

Status Tg29::writeRegister(std::uint8_t address, std::uint8_t value, std::uint32_t timeout_ms) const
{
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Tg29::updateRegisterBits(std::uint8_t address, std::uint8_t mask, std::uint8_t value,
                                std::uint32_t timeout_ms) const
{
    std::uint8_t previous{};
    Status status = readRegister(address, previous, timeout_ms);
    if (isError(status))
        return status;
    const std::uint8_t updated = static_cast<std::uint8_t>((previous & static_cast<std::uint8_t>(~mask)) |
                                                            (value & mask));
    return updated == previous ? Status::ok : writeRegister(address, updated, timeout_ms);
}

Status Tg29::readAdc14(std::uint8_t address, std::uint16_t &value, std::uint32_t timeout_ms) const
{
    std::uint8_t data[2]{};
    const Status status = readRegisters(address, data, sizeof(data), timeout_ms);
    if (isError(status))
        return status;
    value = static_cast<std::uint16_t>((static_cast<std::uint16_t>(data[0] & 0x3FU) << 8U) | data[1]);
    return Status::ok;
}

Status Tg29::readSelectedAdc(std::uint8_t source, std::uint16_t &value, std::uint32_t timeout_ms) const
{
    if (source > 3U)
        return Status::invalid_argument;
    Status status = updateRegisterBits(reg::adc_select, 0x03U, source, timeout_ms);
    if (isError(status))
        return status;
    return readAdc14(reg::adc_data, value, timeout_ms);
}

Status Tg29::setInterruptRegisters(std::uint64_t mask, std::uint8_t base,
                                    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    const bool enable_registers = base == reg::irq_enable0;
    for (std::uint8_t i = 0; i < 5U; ++i)
    {
        const std::uint8_t field_mask = enable_registers ? kIrqEnableMasks[i] : kIrqStatusMasks[i];
        const std::uint8_t desired = static_cast<std::uint8_t>((mask >> (8U * i)) & field_mask);
        if (enable_registers)
        {
            const Status status = updateRegisterBits(static_cast<std::uint8_t>(base + i), field_mask,
                                                     desired, timeout_ms);
            if (isError(status))
                return status;
        }
        else if (desired != 0U)
        {
            const Status status = writeRegister(static_cast<std::uint8_t>(base + i), desired, timeout_ms);
            if (isError(status))
                return status;
        }
    }
    return Status::ok;
}
}
