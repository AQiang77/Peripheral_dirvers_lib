#include <pdl/drivers/charge/tg29/tg29.hpp>

#include <pdl/core/log.hpp>
#include "tg29_registers.hpp"

namespace pdl::charge
{
    namespace
    {
        namespace reg = tg29_registers;

        constexpr std::uint8_t kIrqRegisterCount = 5U;

        constexpr std::uint8_t irqByte(std::uint64_t mask, std::uint8_t index) noexcept
        {
            return static_cast<std::uint8_t>((mask >> (8U * index)) & 0xFFU);
        }

        bool isValidDcdc(Tg29Dcdc dcdc) noexcept
        {
            return static_cast<std::uint8_t>(dcdc) <= 3U;
        }

        bool isValidLdo(Tg29Ldo ldo) noexcept
        {
            return static_cast<std::uint8_t>(ldo) <= 12U;
        }

        std::uint8_t dcdcVoltageRegister(Tg29Dcdc dcdc) noexcept
        {
            return static_cast<std::uint8_t>(reg::dcdc1_voltage + static_cast<std::uint8_t>(dcdc));
        }

        bool encodeDcdcVoltage(Tg29Dcdc dcdc, std::uint16_t millivolts,
                               std::uint8_t &code) noexcept
        {
            if (!isValidDcdc(dcdc))
                return false;

            if (dcdc == Tg29Dcdc::dcdc4)
            {
                if (millivolts < 1000U || millivolts > 3400U)
                    return false;
                code = static_cast<std::uint8_t>((millivolts - 1000U) / 100U);
                return true;
            }

            if (millivolts < 500U)
                return false;
            if (millivolts <= 1200U)
            {
                code = static_cast<std::uint8_t>((millivolts - 500U) / 10U);
                return true;
            }

            if (millivolts < 1220U)
            {
                code = 70U;
                return true;
            }

            if (dcdc == Tg29Dcdc::dcdc2 && millivolts > 1540U && millivolts < 1600U)
                millivolts = 1540U;

            const std::uint16_t maximum = dcdc == Tg29Dcdc::dcdc2   ? 3400U
                                          : dcdc == Tg29Dcdc::dcdc3 ? 1840U
                                                                    : 1540U;
            if (millivolts > maximum)
                millivolts = maximum;
            code = (dcdc == Tg29Dcdc::dcdc2 && millivolts >= 1600U)
                       ? static_cast<std::uint8_t>(88U + ((millivolts - 1600U) / 100U))
                       : static_cast<std::uint8_t>(71U + ((millivolts - 1220U) / 20U));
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
            return static_cast<std::uint8_t>(1U << (index >= 8U ? index - 8U : index));
        }

    } // namespace

    Tg29::Tg29(I2cDevice &device) noexcept : device_(device) {}

    Status Tg29::initialize()
    {
        if (initialized_)
            return Status::already_initialized;

        PDL_LOGI("Initializing TG29");
        Status status = device_.initialize();
        if (isError(status))
            return status;

        // TG29 V1.0 has no identity register. REG00 is used only as a bus probe.
        std::uint8_t probe{};
        status = readRegister(reg::status0, probe, 100U);
        if (isError(status))
        {
            device_.deinitialize();
            return status;
        }

        initialized_ = true;
        PDL_LOGI("TG29 initialized");
        return Status::ok;
    }

    Status Tg29::deinitialize()
    {
        if (!initialized_)
            return Status::not_initialized;
        const Status status = device_.deinitialize();
        if (isOk(status))
            initialized_ = false;
        return status;
    }

    bool Tg29::isInitialized() const noexcept { return initialized_; }

    Status Tg29::setFuelGaugeEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::module_enable0, reg::module0_gauge, enabled ? reg::module0_gauge : 0U, timeout_ms);
    }

    Status Tg29::resetFuelGauge(bool resetParameters, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        return writeRegister(reg::gauge_reset, resetParameters ? (1U << 3U) : (1U << 2U), timeout_ms);
    }

    Status Tg29::setFuelGaugeThresholds(std::uint8_t warning_percent,
                                        std::uint8_t shutdown_percent,
                                        std::uint32_t timeout_ms) const
    {
        if (warning_percent < 5U || warning_percent > 20U || shutdown_percent > 15U ||
            warning_percent < shutdown_percent)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready
                              : writeRegister(reg::low_battery,
                                              static_cast<std::uint8_t>(((warning_percent - 5U) << 4U) |
                                                                        shutdown_percent),
                                              timeout_ms);
    }

    Status Tg29::setBackupBatteryChargingEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::module_enable1, reg::module1_backup_charge, enabled ? reg::module1_backup_charge : 0U, timeout_ms);
    }

    Status Tg29::setBackupBatteryTerminationVoltage(Tg29BackupBatteryTerminationVoltage voltage,
                                                    std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(voltage) > 7U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::button_battery_voltage, 0x07U, static_cast<std::uint8_t>(voltage), timeout_ms);
    }

    Status Tg29::setChargerEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::module_enable1, reg::module1_charge, enabled ? reg::module1_charge : 0U, timeout_ms);
    }

    Status Tg29::setChargeCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms) const
    {
        if (milliamps > 3008U || (milliamps % 64U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_current, 0x3FU, static_cast<std::uint8_t>(milliamps / 64U), timeout_ms);
    }

    Status Tg29::setPrechargeCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms) const
    {
        if (milliamps > 960U || (milliamps % 64U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::precharge_current, 0x0FU, static_cast<std::uint8_t>(milliamps / 64U), timeout_ms);
    }

    Status Tg29::setTerminationCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms) const
    {
        if (milliamps > 960U || (milliamps % 64U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::termination_current, 0x0FU, static_cast<std::uint8_t>(milliamps / 64U), timeout_ms);
    }

    Status Tg29::setChargeTerminationEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::termination_current, 1U << 4U, enabled ? (1U << 4U) : 0U, timeout_ms);
    }

    Status Tg29::setChargeTerminationDuringDpmEnabled(bool enabled,
                                                      std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        // REG63[5] is named "DPM to disable charger terminal". Zero keeps
        // termination active while DPM or thermal regulation is in effect.
        return isError(ready) ? ready : updateRegisterBits(reg::termination_current, 1U << 5U, enabled ? 0U : (1U << 5U), timeout_ms);
    }

    Status Tg29::setChargeVoltage(Tg29ChargeVoltage voltage, std::uint32_t timeout_ms) const
    {
        const auto code = static_cast<std::uint8_t>(voltage);
        if (code > 7U || code == 5U || code == 6U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_voltage, 0x07U, code, timeout_ms);
    }

    Status Tg29::setThermalRegulationLevel(Tg29ThermalRegulationLevel level,
                                           std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(level) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::thermal_regulation, 0x03U, static_cast<std::uint8_t>(level), timeout_ms);
    }

    Status Tg29::setPrechargeSafetyTimerEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_timer, 1U << 2U, enabled ? (1U << 2U) : 0U, timeout_ms);
    }

    Status Tg29::setPrechargeSafetyTimer(Tg29PrechargeSafetyTimer timer,
                                         std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(timer) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_timer, 0x03U, static_cast<std::uint8_t>(timer), timeout_ms);
    }

    Status Tg29::setFastChargeSafetyTimerEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_timer, 1U << 6U, enabled ? (1U << 6U) : 0U, timeout_ms);
    }

    Status Tg29::setFastChargeSafetyTimer(Tg29FastChargeSafetyTimer timer,
                                          std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(timer) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_timer, 0x30U, static_cast<std::uint8_t>(timer) << 4U, timeout_ms);
    }

    Status Tg29::setSafetyTimerSlowDuringDpm(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_timer, 1U << 7U, enabled ? (1U << 7U) : 0U, timeout_ms);
    }

    Status Tg29::setBatteryDetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::battery_detection, 1U, enabled ? 1U : 0U, timeout_ms);
    }

    Status Tg29::setBatteryTemperatureMonitoringEnabled(bool enabled,
                                                        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
                                            // REG50[4]=0 selects TS as the battery-temperature input. A one
                                            // selects an external fixed input that does not affect charging.
                                            reg::ts_config, 1U << 4U, enabled ? 0U : (1U << 4U), timeout_ms);
    }

    Status Tg29::setJeitaEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::jeita_enable, 1U, enabled ? 1U : 0U, timeout_ms);
    }

    Status Tg29::setInputVoltageLimitMv(std::uint16_t millivolts,
                                        std::uint32_t timeout_ms) const
    {
        if (millivolts < 3880U || millivolts > 5080U || ((millivolts - 3880U) % 80U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::input_voltage_limit, 0x0FU,
            static_cast<std::uint8_t>((millivolts - 3880U) / 80U), timeout_ms);
    }

    Status Tg29::setInputCurrentLimitMa(std::uint16_t milliamps,
                                        std::uint32_t timeout_ms) const
    {
        if (milliamps < 100U || milliamps > 3250U || ((milliamps - 100U) % 50U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::input_current_limit, 0x3FU,
            static_cast<std::uint8_t>((milliamps - 100U) / 50U), timeout_ms);
    }

    Status Tg29::readInputVoltageLimitMv(std::uint16_t &millivolts,
                                         std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t value{};
        const Status result = readRegister(reg::input_voltage_limit, value, timeout_ms);
        if (isError(result))
            return result;
        millivolts = static_cast<std::uint16_t>(3880U + (value & 0x0FU) * 80U);
        return Status::ok;
    }

    Status Tg29::readInputCurrentLimitMa(std::uint16_t &milliamps,
                                         std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t value{};
        const Status result = readRegister(reg::input_current_limit, value, timeout_ms);
        if (isError(result))
            return result;
        milliamps = static_cast<std::uint16_t>(100U + (value & 0x3FU) * 50U);
        return Status::ok;
    }

    Status Tg29::readChargeSettings(Tg29ChargeSettings &settings,
                                    std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t enable{}, precharge{}, charge{}, termination{}, voltage{};
        std::uint8_t thermal{}, timer{}, detection{}, ts{}, jeita{};
        const std::uint8_t addresses[] = {
            reg::module_enable1, reg::precharge_current, reg::charge_current,
            reg::termination_current, reg::charge_voltage, reg::thermal_regulation,
            reg::charge_timer, reg::battery_detection, reg::ts_config, reg::jeita_enable,
        };
        std::uint8_t *values[] = {&enable, &precharge, &charge, &termination, &voltage,
                                  &thermal, &timer, &detection, &ts, &jeita};
        for (std::size_t index = 0; index < sizeof(addresses); ++index)
        {
            const Status result = readRegister(addresses[index], *values[index], timeout_ms);
            if (isError(result))
                return result;
        }
        Tg29ChargeSettings value{};
        value.charger_enabled = (enable & reg::module1_charge) != 0U;
        value.charge_current_ma = static_cast<std::uint16_t>(charge & 0x3FU) * 64U;
        value.precharge_current_ma = static_cast<std::uint16_t>(precharge & 0x0FU) * 64U;
        value.termination_current_ma = static_cast<std::uint16_t>(termination & 0x0FU) * 64U;
        value.termination_enabled = (termination & (1U << 4U)) != 0U;
        value.termination_during_dpm_enabled = (termination & (1U << 5U)) == 0U;
        switch (voltage & 0x07U)
        {
        case 0U: value.charge_voltage = Tg29ChargeVoltage::mv_4000; break;
        case 1U: value.charge_voltage = Tg29ChargeVoltage::mv_4100; break;
        case 2U: value.charge_voltage = Tg29ChargeVoltage::mv_4200; break;
        case 3U: value.charge_voltage = Tg29ChargeVoltage::mv_4350; break;
        case 4U: value.charge_voltage = Tg29ChargeVoltage::mv_4400; break;
        case 7U: value.charge_voltage = Tg29ChargeVoltage::mv_5000; break;
        default: return Status::invalid_data;
        }
        value.thermal_regulation = static_cast<Tg29ThermalRegulationLevel>(thermal & 0x03U);
        value.precharge_timer_enabled = (timer & (1U << 2U)) != 0U;
        value.precharge_timer = static_cast<Tg29PrechargeSafetyTimer>(timer & 0x03U);
        value.fast_charge_timer_enabled = (timer & (1U << 6U)) != 0U;
        value.fast_charge_timer = static_cast<Tg29FastChargeSafetyTimer>((timer >> 4U) & 0x03U);
        value.safety_timer_slow_during_dpm = (timer & (1U << 7U)) != 0U;
        value.battery_detection_enabled = (detection & 1U) != 0U;
        value.battery_temperature_monitoring_enabled = (ts & (1U << 4U)) == 0U;
        value.jeita_enabled = (jeita & 1U) != 0U;
        settings = value;
        return Status::ok;
    }

    Status Tg29::setTsLowToNormalHysteresisMv(std::uint16_t millivolts,
                                              std::uint32_t timeout_ms) const
    {
        if (millivolts > 4080U || (millivolts % 16U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::ts_hys_l2h, static_cast<std::uint8_t>(millivolts / 16U), timeout_ms);
    }

    Status Tg29::setTsHighToNormalHysteresisMv(std::uint16_t millivolts,
                                               std::uint32_t timeout_ms) const
    {
        if (millivolts > 1020U || (millivolts % 4U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::ts_hys_h2l, static_cast<std::uint8_t>(millivolts / 4U), timeout_ms);
    }

    Status Tg29::setTsChargeLowTemperatureThresholdMv(std::uint16_t millivolts,
                                                      std::uint32_t timeout_ms) const
    {
        if (millivolts > 8160U || (millivolts % 32U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::ts_vltf_chg, static_cast<std::uint8_t>(millivolts / 32U), timeout_ms);
    }

    Status Tg29::setTsChargeHighTemperatureThresholdMv(std::uint16_t millivolts,
                                                       std::uint32_t timeout_ms) const
    {
        if (millivolts > 510U || (millivolts % 2U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::ts_vhtf_chg, static_cast<std::uint8_t>(millivolts / 2U), timeout_ms);
    }

    Status Tg29::setTsWorkLowTemperatureThresholdMv(std::uint16_t millivolts,
                                                    std::uint32_t timeout_ms) const
    {
        if (millivolts > 8160U || (millivolts % 32U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::ts_vltf_work, static_cast<std::uint8_t>(millivolts / 32U), timeout_ms);
    }

    Status Tg29::setTsWorkHighTemperatureThresholdMv(std::uint16_t millivolts,
                                                     std::uint32_t timeout_ms) const
    {
        if (millivolts > 510U || (millivolts % 2U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::ts_vhtf_work, static_cast<std::uint8_t>(millivolts / 2U), timeout_ms);
    }

    Status Tg29::setJeitaCoolCurrentRatio(Tg29JeitaCurrentRatio ratio,
                                          std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(ratio) > 2U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::jeita_cv, 0x30U, static_cast<std::uint8_t>(ratio) << 4U, timeout_ms);
    }

    Status Tg29::setJeitaWarmCurrentRatio(Tg29JeitaCurrentRatio ratio,
                                          std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(ratio) > 2U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::jeita_cv, 0xC0U, static_cast<std::uint8_t>(ratio) << 6U, timeout_ms);
    }

    Status Tg29::setJeitaCoolTemperatureMv(std::uint16_t millivolts,
                                           std::uint32_t timeout_ms) const
    {
        if (millivolts > 4080U || (millivolts % 16U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::jeita_cool, static_cast<std::uint8_t>(millivolts / 16U), timeout_ms);
    }

    Status Tg29::setJeitaWarmTemperatureMv(std::uint16_t millivolts,
                                           std::uint32_t timeout_ms) const
    {
        if (millivolts > 2040U || (millivolts % 8U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(
            reg::jeita_warm, static_cast<std::uint8_t>(millivolts / 8U), timeout_ms);
    }

    Status Tg29::setBc12DetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::module_enable0, reg::module0_bc12,
            enabled ? reg::module0_bc12 : 0U, timeout_ms);
    }

    Status Tg29::readBc12DetectionResult(Tg29BcDetectResult &result,
                                         std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t value{};
        const Status status = readRegister(reg::bc_detect, value, timeout_ms);
        if (isError(status))
            return status;
        switch ((value >> 5U) & 0x07U)
        {
        case 1U: result = Tg29BcDetectResult::sdp; break;
        case 2U: result = Tg29BcDetectResult::cdp; break;
        case 3U: result = Tg29BcDetectResult::dcp; break;
        default: result = Tg29BcDetectResult::unknown; break;
        }
        return Status::ok;
    }

    Status Tg29::setBoostEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::module_enable1, reg::module1_boost,
            enabled ? reg::module1_boost : 0U, timeout_ms);
    }

    Status Tg29::setBoostVoltageMv(std::uint16_t millivolts,
                                   std::uint32_t timeout_ms) const
    {
        if (millivolts < 4550U || millivolts > 5510U || ((millivolts - 4550U) % 64U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::boost, 0xF0U, static_cast<std::uint8_t>((millivolts - 4550U) / 64U) << 4U,
            timeout_ms);
    }

    Status Tg29::setBoostDisableThreshold(Tg29BoostDisableThreshold threshold,
                                          std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(threshold) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::boost, 0x0CU, static_cast<std::uint8_t>(threshold) << 2U, timeout_ms);
    }

    Status Tg29::setBoostCurrentLimit(Tg29BoostCurrentLimit limit,
                                      std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(limit) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::boost, 0x03U, static_cast<std::uint8_t>(limit), timeout_ms);
    }

    Status Tg29::setGreenModeEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::low_power, 1U, enabled ? 1U : 0U, timeout_ms);
    }

    Status Tg29::setAutoSleepEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::sleep, 1U << 6U, enabled ? (1U << 6U) : 0U, timeout_ms);
    }

    Status Tg29::setAutoSleepRailMap(std::uint32_t rail_mask,
                                     std::uint32_t timeout_ms) const
    {
        if ((rail_mask & ~autoSleepAll) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        const std::uint8_t maps[] = {
            static_cast<std::uint8_t>((rail_mask & 0x07U) |
                                      ((rail_mask >> 4U) & 0x0FU) << 4U),
            static_cast<std::uint8_t>(((rail_mask >> 8U) & 0x0FU) |
                                      (((rail_mask >> 12U) & 0x0FU) << 4U)),
            static_cast<std::uint8_t>((rail_mask >> 16U) & 0x03U),
        };
        const std::uint8_t addresses[] = {reg::auto_sleep_map0, reg::auto_sleep_map1,
                                          reg::auto_sleep_map2};
        for (std::size_t index = 0; index < 3U; ++index)
        {
            const Status result = writeRegister(addresses[index], maps[index], timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Tg29::setFastPowerOnEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::fast_power_on4, 1U << 5U, enabled ? (1U << 5U) : 0U, timeout_ms);
    }

    Status Tg29::setFastWakeupEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::fast_power_on4, 1U << 4U, enabled ? (1U << 4U) : 0U, timeout_ms);
    }

    Status Tg29::setFastPowerOnSequence(Tg29Dcdc dcdc, Tg29PowerOnSequence sequence,
                                        std::uint32_t timeout_ms) const
    {
        if (dcdc == Tg29Dcdc::dcdc4)
            return Status::unsupported;
        if (!isValidDcdc(dcdc) || static_cast<std::uint8_t>(sequence) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::fast_power_on0, static_cast<std::uint8_t>(0x03U << (2U * static_cast<std::uint8_t>(dcdc))),
            static_cast<std::uint8_t>(sequence) << (2U * static_cast<std::uint8_t>(dcdc)), timeout_ms);
    }

    Status Tg29::setFastPowerOnSequence(Tg29Ldo ldo, Tg29PowerOnSequence sequence,
                                        std::uint32_t timeout_ms) const
    {
        if (!isValidLdo(ldo) || static_cast<std::uint8_t>(sequence) > 3U)
            return Status::invalid_argument;
        const auto index = static_cast<std::uint8_t>(ldo);
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (index == 12U)
            return updateRegisterBits(reg::fast_power_on4, 0x03U,
                                      static_cast<std::uint8_t>(sequence), timeout_ms);
        const std::uint8_t map = index < 4U ? reg::fast_power_on1
                                  : index < 8U ? reg::fast_power_on2 : reg::fast_power_on3;
        const std::uint8_t slot = index % 4U;
        return updateRegisterBits(map, static_cast<std::uint8_t>(0x03U << (2U * slot)),
                                  static_cast<std::uint8_t>(sequence) << (2U * slot), timeout_ms);
    }

    Status Tg29::setChargeLedMode(Tg29ChargeLedMode mode, std::uint32_t timeout_ms) const
    {
        const auto value = static_cast<std::uint8_t>(mode);
        if (value > 6U || (value > 3U && value != 6U))
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::charge_led, 0x07U, value, timeout_ms);
    }

    Status Tg29::setChargeLedOutput(Tg29ChargeLedOutput output, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(output) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::charge_led, 0x30U, static_cast<std::uint8_t>(output) << 4U, timeout_ms);
    }

    Status Tg29::setChargeLedBreathingEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(
            reg::charge_led, 1U << 6U, enabled ? (1U << 6U) : 0U, timeout_ms);
    }

    Status Tg29::setDcdcEnabled(Tg29Dcdc dcdc, bool enabled, std::uint32_t timeout_ms) const
    {
        if (dcdc == Tg29Dcdc::dcdc4)
            return Status::unsupported;
        if (!isValidDcdc(dcdc))
            return Status::invalid_argument;
        const auto mask = static_cast<std::uint8_t>(1U << static_cast<std::uint8_t>(dcdc));
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::dcdc_enable, mask, enabled ? mask : 0U, timeout_ms);
    }

    Status Tg29::setDcdcVoltageMv(Tg29Dcdc dcdc, std::uint16_t millivolts,
                                  std::uint32_t timeout_ms) const
    {
        if (dcdc == Tg29Dcdc::dcdc4)
            return Status::unsupported;
        std::uint8_t code{};
        if (!encodeDcdcVoltage(dcdc, millivolts, code))
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(dcdcVoltageRegister(dcdc), 0x7FU, code, timeout_ms);
    }

    Status Tg29::setDcdcMode(Tg29Dcdc dcdc, Tg29DcdcMode mode, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(dcdc) > 3U || static_cast<std::uint8_t>(mode) > 1U)
            return Status::invalid_argument;
        if (dcdc == Tg29Dcdc::dcdc4)
            return Status::unsupported;
        const auto mask = static_cast<std::uint8_t>(1U << (2U + static_cast<std::uint8_t>(dcdc)));
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::dcdc_mode, mask, mode == Tg29DcdcMode::forced_pwm ? mask : 0U, timeout_ms);
    }

    Status Tg29::setDcdcDvmEnabled(Tg29Dcdc dcdc, bool enabled, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(dcdc) > 2U)
            return Status::unsupported;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(dcdcVoltageRegister(dcdc), 1U << 7U, enabled ? (1U << 7U) : 0U, timeout_ms);
    }

    Status Tg29::setDcdcDvmRamp(Tg29DcdcDvmRamp ramp, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(ramp) > 1U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::dcdc_dvm, 1U, static_cast<std::uint8_t>(ramp), timeout_ms);
    }

    Status Tg29::setDcdcFrequencySpreadEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::dcdc_mode, 1U << 7U, enabled ? (1U << 7U) : 0U, timeout_ms);
    }

    Status Tg29::setDcdcFrequencySpreadRange(Tg29DcdcSpreadRange range,
                                             std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(range) > 1U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::dcdc_mode, 1U << 6U, static_cast<std::uint8_t>(range) << 6U, timeout_ms);
    }

    Status Tg29::setLdoEnabled(Tg29Ldo ldo, bool enabled, std::uint32_t timeout_ms) const
    {
        if (!isValidLdo(ldo))
            return Status::invalid_argument;
        const auto mask = ldoEnableMask(ldo);
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(ldoEnableRegister(ldo), mask, enabled ? mask : 0U, timeout_ms);
    }

    Status Tg29::setLdoVoltageMv(Tg29Ldo ldo, std::uint16_t millivolts,
                                 std::uint32_t timeout_ms) const
    {
        if (!isValidLdo(ldo))
            return Status::invalid_argument;
        const auto index = static_cast<std::uint8_t>(ldo);
        const std::uint16_t maximum = index == 12U ? 1400U : 3500U;
        const std::uint16_t step = index == 12U ? 50U : 100U;
        if (millivolts < 500U || millivolts > maximum)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(ldoVoltageRegister(ldo), 0x1FU, static_cast<std::uint8_t>((millivolts - 500U) / step), timeout_ms);
    }

    Status Tg29::setInternalOffDischargeEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::discharge, 1U << 2U, enabled ? (1U << 2U) : 0U, timeout_ms);
    }

    Status Tg29::setThermalShutdownEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::thermal_shutdown, 1U, enabled ? 1U : 0U, timeout_ms);
    }

    Status Tg29::setThermalShutdownLevel(Tg29ThermalShutdownLevel level,
                                         std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(level) > 2U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::thermal_shutdown, 0x06U, static_cast<std::uint8_t>(level) << 1U, timeout_ms);
    }

    Status Tg29::setSleepEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::sleep, 1U, enabled ? 1U : 0U, timeout_ms);
    }

    Status Tg29::wakeup(std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::sleep, 1U << 1U, 1U << 1U, timeout_ms);
    }

    Status Tg29::setWakeupVoltageMode(Tg29WakeupVoltageMode mode, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(mode) > 1U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::sleep, 1U << 2U, static_cast<std::uint8_t>(mode) << 2U, timeout_ms);
    }

    Status Tg29::setIrqWakeupEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::sleep, 1U << 5U, enabled ? (1U << 5U) : 0U, timeout_ms);
    }

    Status Tg29::softPowerOff(std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(reg::soft_poweroff, 1U, timeout_ms);
    }

    Status Tg29::restart(std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(reg::soft_poweroff, 1U << 1U, timeout_ms);
    }

    Status Tg29::setLongPressPowerOffEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::pwroff_enable, 1U << 1U, enabled ? (1U << 1U) : 0U, timeout_ms);
    }

    Status Tg29::setLongPressPowerOffRestarts(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::pwroff_enable, 1U, enabled ? 1U : 0U, timeout_ms);
    }

    Status Tg29::setPwrokRestartEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::soft_poweroff, 1U << 3U, enabled ? (1U << 3U) : 0U, timeout_ms);
    }

    Status Tg29::setLdoOverCurrentPowerOffEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::pwroff_enable, 1U << 3U, enabled ? (1U << 3U) : 0U, timeout_ms);
    }

    Status Tg29::setDcdcUnderVoltagePowerOffEnabled(Tg29Dcdc dcdc, bool enabled,
                                                    std::uint32_t timeout_ms) const
    {
        if (dcdc == Tg29Dcdc::dcdc4)
            return Status::unsupported;
        if (!isValidDcdc(dcdc))
            return Status::invalid_argument;
        const auto mask = static_cast<std::uint8_t>(1U << static_cast<std::uint8_t>(dcdc));
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::dcdc_fault_poweroff, mask, enabled ? mask : 0U, timeout_ms);
    }

    Status Tg29::setDcdcOverVoltagePowerOffEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::dcdc_fault_poweroff, 1U << 4U, enabled ? (1U << 4U) : 0U, timeout_ms);
    }

    Status Tg29::setVsysPowerOffThresholdMv(std::uint16_t millivolts,
                                            std::uint32_t timeout_ms) const
    {
        if (millivolts < 2600U || millivolts > 3300U || ((millivolts - 2600U) % 100U) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::vsys_poweroff, 0x70U, static_cast<std::uint8_t>((millivolts - 2600U) / 100U) << 4U, timeout_ms);
    }

    Status Tg29::setPowerOffSequenceEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::vsys_poweroff, 1U, enabled ? 1U : 0U, timeout_ms);
    }

    Status Tg29::setPwrokCheckEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::vsys_poweroff, 1U << 2U, enabled ? (1U << 2U) : 0U, timeout_ms);
    }

    Status Tg29::setPowerOffDelayEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::vsys_poweroff, 1U << 1U, enabled ? (1U << 1U) : 0U, timeout_ms);
    }

    Status Tg29::setIrqLevel(Tg29IrqLevel level, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(level) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::key_levels, 0x30U, static_cast<std::uint8_t>(level) << 4U, timeout_ms);
    }

    Status Tg29::setPowerOffKeyLevel(Tg29PowerKeyLevel level, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(level) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::key_levels, 0x0CU, static_cast<std::uint8_t>(level) << 2U, timeout_ms);
    }

    Status Tg29::setPowerOnKeyLevel(Tg29PowerOnLevel level, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(level) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::key_levels, 0x03U, static_cast<std::uint8_t>(level), timeout_ms);
    }

    Status Tg29::readPowerOnCause(Tg29PowerOnCause &cause, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t raw{};
        const Status result = readRegister(reg::pwron_status, raw, timeout_ms);
        if (isError(result))
            return result;
        Tg29PowerOnCause value{};
        value.raw = raw;
        value.vbus_inserted = (raw & (1U << 2U)) != 0U;
        value.irq_pin = (raw & (1U << 1U)) != 0U;
        value.power_key = (raw & 1U) != 0U;
        cause = value;
        return Status::ok;
    }

    Status Tg29::readPowerOffCause(Tg29PowerOffCause &cause, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t raw{};
        const Status result = readRegister(reg::pwroff_status, raw, timeout_ms);
        if (isError(result))
            return result;
        Tg29PowerOffCause value{};
        value.raw = raw;
        value.die_over_temperature = (raw & (1U << 7U)) != 0U;
        value.dcdc_over_voltage = (raw & (1U << 6U)) != 0U;
        value.dcdc_under_voltage = (raw & (1U << 5U)) != 0U;
        value.ldo_over_current = (raw & (1U << 4U)) != 0U;
        value.vsys_under_voltage = (raw & (1U << 3U)) != 0U;
        value.software = (raw & (1U << 1U)) != 0U;
        value.power_key = (raw & 1U) != 0U;
        cause = value;
        return Status::ok;
    }

    Status Tg29::setWatchdogEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::module_enable1, reg::module1_watchdog, enabled ? reg::module1_watchdog : 0U, timeout_ms);
    }

    Status Tg29::setWatchdogTimeout(Tg29WatchdogTimeout timeout, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(timeout) > 7U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::watchdog, reg::watchdog_timeout_mask, static_cast<std::uint8_t>(timeout), timeout_ms);
    }

    Status Tg29::setWatchdogAction(Tg29WatchdogAction action, std::uint32_t timeout_ms) const
    {
        if (static_cast<std::uint8_t>(action) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : updateRegisterBits(reg::watchdog, reg::watchdog_action_mask, static_cast<std::uint8_t>(action) << 4U, timeout_ms);
    }

    Status Tg29::clearWatchdog(std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        // REG1A[3] is a self-clearing command. Do not read-modify-write it.
        return isError(ready) ? ready : writeRegister(reg::watchdog, reg::watchdog_clear, timeout_ms);
    }

    Status Tg29::configureTsCurrentSource(Tg29TsCurrentSourceMode mode, Tg29TsCurrent current,
                                          std::uint32_t timeout_ms) const
    {
        const auto mode_value = static_cast<std::uint8_t>(mode);
        if (mode_value > 3U ||
            static_cast<std::uint8_t>(current) > 3U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        const auto value = static_cast<std::uint8_t>((mode_value << 2U) |
                                                     static_cast<std::uint8_t>(current));
        return updateRegisterBits(reg::ts_config, 0x0FU, value, timeout_ms);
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
        value.batfet_open = (raw[0] & reg::status0_batfet_on) != 0U;
        value.batfet_on = (raw[0] & reg::status0_batfet_on) != 0U;
        value.battery_present = (raw[0] & reg::status0_battery_present) != 0U;
        value.battery_active = (raw[0] & reg::status0_battery_active) != 0U;
        value.thermal_regulation = (raw[0] & reg::status0_thermal_regulation) != 0U;
        value.current_limited = (raw[0] & reg::status0_current_limit) != 0U;
        value.input_voltage_limited = (raw[1] & reg::status1_vindpm) != 0U;
        value.system_on = (raw[1] & reg::status1_system_on) != 0U;
        switch ((raw[1] & reg::status1_battery_current_direction_mask) >> 5U)
        {
        case 0U:
            value.battery_current_direction = Tg29BatteryCurrentDirection::standby;
            break;
        case 1U:
            value.battery_current_direction = Tg29BatteryCurrentDirection::charging;
            break;
        case 2U:
            value.battery_current_direction = Tg29BatteryCurrentDirection::discharging;
            break;
        default:
            value.battery_current_direction = Tg29BatteryCurrentDirection::unknown;
            break;
        }
        switch (raw[1] & 0x07U)
        {
        case 0U:
            value.charge_state = Tg29ChargeState::trickle;
            break;
        case 1U:
            value.charge_state = Tg29ChargeState::precharge;
            break;
        case 2U:
            value.charge_state = Tg29ChargeState::constant_current;
            break;
        case 3U:
            value.charge_state = Tg29ChargeState::constant_voltage;
            break;
        case 4U:
            value.charge_state = Tg29ChargeState::complete;
            break;
        case 5U:
            value.charge_state = Tg29ChargeState::not_charging;
            break;
        default:
            value.charge_state = Tg29ChargeState::unknown;
            break;
        }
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
        value.vbus_over_voltage = (raw & reg::fault_vbus_over_voltage) != 0U;
        value.dcdc_over_voltage = (raw & reg::fault_dcdc_over_voltage) != 0U;
        value.vsys_over_voltage = (raw & reg::fault_vsys_over_voltage) != 0U;
        value.battery_under_voltage = (raw & reg::fault_vbat_uvlo) != 0U;
        value.battery_over_temperature = (raw & reg::fault_battery_over_temperature) != 0U;
        value.battery_under_temperature = (raw & reg::fault_battery_under_temperature) != 0U;
        status = value;
        return Status::ok;
    }

    Status Tg29::clearFaults(std::uint8_t mask, std::uint32_t timeout_ms) const
    {
        if ((mask & static_cast<std::uint8_t>(~reg::fault_mask)) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(reg::fault, mask, timeout_ms);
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
        if ((channels & static_cast<std::uint8_t>(~adcAll)) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        return isError(ready) ? ready : writeRegister(reg::adc_enable, channels, timeout_ms);
    }

    Status Tg29::readBatteryVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint16_t raw{};
        const Status result = readAdc14(reg::battery_voltage, raw, timeout_ms);
        if (isOk(result))
            millivolts = raw;
        return result;
    }

    Status Tg29::readVbusVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint16_t raw{};
        const Status result = readAdc14(reg::vbus_voltage, raw, timeout_ms);
        if (isOk(result))
            millivolts = raw;
        return result;
    }

    Status Tg29::readSystemVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint16_t raw{};
        const Status result = readAdc14(reg::system_voltage, raw, timeout_ms);
        if (isOk(result))
            millivolts = raw;
        return result;
    }

    Status Tg29::readTsVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint16_t raw{};
        const Status result = readSelectedAdc(0U, raw, timeout_ms);
        if (isOk(result))
            millivolts = static_cast<std::uint16_t>(raw / 2U);
        return result;
    }

    Status Tg29::readDieTemperatureC(float &degrees_celsius, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint16_t raw{};
        const Status result = readSelectedAdc(1U, raw, timeout_ms);
        if (isOk(result))
            degrees_celsius = (753.0F - static_cast<float>(raw)) / 1.73F;
        return result;
    }

    Status Tg29::readVmidVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint16_t raw{};
        const Status result = readSelectedAdc(2U, raw, timeout_ms);
        if (isOk(result))
            millivolts = raw;
        return result;
    }

    Status Tg29::readBackupVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint16_t raw{};
        const Status result = readSelectedAdc(3U, raw, timeout_ms);
        if (isOk(result))
            millivolts = raw;
        return result;
    }

    Status Tg29::setInterruptsEnabled(std::uint64_t mask, std::uint32_t timeout_ms) const
    {
        if ((mask & ~irqAll) != 0U)
            return Status::invalid_argument;
        return setInterruptRegisters(mask, reg::irq_enable0, timeout_ms);
    }

    Status Tg29::enableInterrupts(std::uint64_t mask, std::uint32_t timeout_ms) const
    {
        if ((mask & ~irqAll) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        for (std::uint8_t i = 0; i < kIrqRegisterCount; ++i)
        {
            const auto bits = irqByte(mask, i);
            if (bits == 0U)
                continue;
            const Status result = updateRegisterBits(static_cast<std::uint8_t>(reg::irq_enable0 + i),
                                                     bits, bits, timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Tg29::disableInterrupts(std::uint64_t mask, std::uint32_t timeout_ms) const
    {
        if ((mask & ~irqAll) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        for (std::uint8_t i = 0; i < kIrqRegisterCount; ++i)
        {
            const auto bits = irqByte(mask, i);
            if (bits == 0U)
                continue;
            const Status result = updateRegisterBits(static_cast<std::uint8_t>(reg::irq_enable0 + i),
                                                     bits, 0U, timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Tg29::readInterruptsEnabled(std::uint64_t &mask, std::uint32_t timeout_ms) const
    {
        return readInterruptRegisters(reg::irq_enable0, mask, timeout_ms);
    }

    Status Tg29::readInterruptsEnabled(std::uint32_t &mask, std::uint32_t timeout_ms) const
    {
        std::uint64_t all{};
        const Status result = readInterruptsEnabled(all, timeout_ms);
        if (!isError(result))
            mask = static_cast<std::uint32_t>(all);
        return result;
    }

    Status Tg29::readInterruptStatus(std::uint64_t &status, std::uint32_t timeout_ms) const
    {
        return readInterruptRegisters(reg::irq_status0, status, timeout_ms);
    }

    Status Tg29::readInterruptStatus(std::uint32_t &status, std::uint32_t timeout_ms) const
    {
        std::uint64_t all{};
        const Status result = readInterruptStatus(all, timeout_ms);
        if (!isError(result))
            status = static_cast<std::uint32_t>(all);
        return result;
    }

    Status Tg29::clearInterrupts(std::uint64_t mask, std::uint32_t timeout_ms) const
    {
        if ((mask & ~irqAll) != 0U)
            return Status::invalid_argument;
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        for (std::uint8_t i = 0; i < kIrqRegisterCount; ++i)
        {
            const auto bits = irqByte(mask, i);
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

    Status Tg29::readRegister(std::uint8_t address, std::uint8_t &value,
                              std::uint32_t timeout_ms) const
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

    Status Tg29::writeRegister(std::uint8_t address, std::uint8_t value,
                               std::uint32_t timeout_ms) const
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
        const Status status = readRegister(address, previous, timeout_ms);
        if (isError(status))
            return status;
        const auto updated = static_cast<std::uint8_t>((previous & static_cast<std::uint8_t>(~mask)) |
                                                       (value & mask));
        return updated == previous ? Status::ok : writeRegister(address, updated, timeout_ms);
    }

    Status Tg29::readAdc14(std::uint8_t address, std::uint16_t &value,
                           std::uint32_t timeout_ms) const
    {
        std::uint8_t data[2]{};
        const Status status = readRegisters(address, data, sizeof(data), timeout_ms);
        if (isError(status))
            return status;
        value = static_cast<std::uint16_t>((static_cast<std::uint16_t>(data[0] & 0x3FU) << 8U) | data[1]);
        return Status::ok;
    }

    Status Tg29::readSelectedAdc(std::uint8_t source, std::uint16_t &value,
                                 std::uint32_t timeout_ms) const
    {
        if (source > 3U)
            return Status::invalid_argument;
        const Status select = updateRegisterBits(reg::adc_select, 0x03U, source, timeout_ms);
        if (isError(select))
            return select;
        return readAdc14(reg::adc_data, value, timeout_ms);
    }

    Status Tg29::setInterruptRegisters(std::uint64_t mask, std::uint8_t base,
                                       std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        for (std::uint8_t i = 0; i < kIrqRegisterCount; ++i)
        {
            const auto desired = irqByte(mask, i);
            const Status result = updateRegisterBits(static_cast<std::uint8_t>(base + i), irqByte(irqAll, i),
                                                     desired, timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Tg29::readInterruptRegisters(std::uint8_t base, std::uint64_t &value,
                                        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint64_t result_value{};
        for (std::uint8_t i = 0; i < kIrqRegisterCount; ++i)
        {
            std::uint8_t byte{};
            const Status result = readRegister(static_cast<std::uint8_t>(base + i), byte, timeout_ms);
            if (isError(result))
                return result;
            result_value |= static_cast<std::uint64_t>(byte & irqByte(irqAll, i)) << (8U * i);
        }
        value = result_value;
        return Status::ok;
    }
}
