#include <pdl/drivers/charge/axp517/axp517.hpp>
#include <pdl/core/log.hpp>
#include "axp517_registers.hpp"

namespace pdl::charge
{
    bool isBatteryCharging(const Axp517PowerStatus &status) noexcept
    {
        // POWER_STATUS.VBUS_PRESENT is a Type-C/PD detection indication and
        // can remain set briefly after the source is removed.  STATUS0's
        // VBUS_GOOD bit is the charger input qualification signal we need for
        // the UI.  Also require the direction field to confirm that current
        // is flowing into the battery; the charge-state field alone can lag
        // during attach/detach transitions.
        if (!status.vbus_good ||
            status.battery_current_direction !=
                Axp517BatteryCurrentDirection::charging)
            return false;

        switch (status.charge_state)
        {
        case Axp517ChargeState::trickle:
        case Axp517ChargeState::precharge:
        case Axp517ChargeState::constant_current:
        case Axp517ChargeState::constant_voltage:
            return true;
        default:
            return false;
        }
    }

    Axp517::Axp517(I2cDevice &device) noexcept
        : device_(device)
    {
    }

    Status Axp517::initialize()
    {
        if (initialized_)
        {
            PDL_LOGW("AXP517 is already initialized");
            return Status::already_initialized;
        }

        PDL_LOGI("Initializing AXP517");

        Status status = device_.initialize();
        if (isError(status))
        {
            PDL_LOGE("Failed to initialize AXP517 transport: %s", statusName(status));
            return status;
        }

        std::uint16_t id{};
        status = readId(id);
        if (isError(status))
        {
            PDL_LOGE("Failed to read AXP517 ID: %s", statusName(status));
            device_.deinitialize();
            return status;
        }

        if (id != 0x1F3A && id != 0xE0C5)
        {
            PDL_LOGE("Unexpected AXP517 ID: 0x%04X", static_cast<unsigned int>(id));
            device_.deinitialize();
            return Status::device_not_found;
        }

        initialized_ = true;
        PDL_LOGI("AXP517 initialized, ID=0x%04X", static_cast<unsigned int>(id));
        return Status::ok;
    }

    Status Axp517::deinitialize()
    {
        if (!initialized_)
        {
            PDL_LOGW("Cannot deinitialize AXP517: not initialized");
            return Status::not_initialized;
        }

        const Status status = device_.deinitialize();
        if (isOk(status))
        {
            initialized_ = false;
            PDL_LOGI("AXP517 deinitialized");
        }
        else
        {
            PDL_LOGE("Failed to deinitialize AXP517: %s", statusName(status));
        }

        return status;
    }

    bool Axp517::isInitialized() const noexcept
    {
        return initialized_;
    }

    Status Axp517::readId(std::uint16_t &id, std::uint32_t timeout_ms) const
    {
        if (timeout_ms == 0)
        {
            PDL_LOGW("Cannot read AXP517 ID: timeout is zero");
            return Status::invalid_argument;
        }

        const std::uint8_t register_address = AXP517_REG_TCPC_VENDOR_ID_L;
        std::uint8_t data[2]{};

        const Status status = device_.writeRead(
            &register_address,
            sizeof(register_address),
            data,
            sizeof(data),
            timeout_ms);
        if (isError(status))
        {
            PDL_LOGE("AXP517 ID read failed: %s", statusName(status));
            return status;
        }

        id = static_cast<std::uint16_t>(data[0]) |
             static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[1]) << 8U);
        PDL_LOGD("Read AXP517 ID: 0x%04X", static_cast<unsigned int>(id));
        return Status::ok;
    }

    Status Axp517::setChargerEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN1,
            AXP517_CHG_EN,
            enabled ? AXP517_CHG_EN : 0U,
            timeout_ms);
    }

    Status Axp517::readChargerEnabled(bool &enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t module_enable{};
        const Status read_status = readRegister(
            AXP517_REG_MOD_EN1, module_enable, timeout_ms);
        if (isError(read_status))
            return read_status;

        enabled = (module_enable & AXP517_CHG_EN) != 0U;
        return Status::ok;
    }

    Status Axp517::setBuckEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN1,
            AXP517_BUCK_EN,
            enabled ? AXP517_BUCK_EN : 0U,
            timeout_ms);
    }

    Status Axp517::setBoostEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN1,
            AXP517_BOOST_EN,
            enabled ? AXP517_BOOST_EN : 0U,
            timeout_ms);
    }

    Status Axp517::setRbfetForceEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_RBFET_CTRL,
            AXP517_RBFET_FORCE_EN,
            enabled ? AXP517_RBFET_FORCE_EN : 0U,
            timeout_ms);
    }

    Status Axp517::readRbfetForceEnabled(bool &enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t rb_fet_control{};
        const Status read_status = readRegister(
            AXP517_REG_RBFET_CTRL, rb_fet_control, timeout_ms);
        if (isError(read_status))
            return read_status;

        enabled = (rb_fet_control & AXP517_RBFET_FORCE_EN) != 0U;
        return Status::ok;
    }

    Status Axp517::configureDischarge(
        bool vbus_force,
        bool vbus_uvlo,
        bool vsys_off,
        std::uint8_t current_select,
        std::uint32_t timeout_ms) const
    {
        if (current_select > 3U)
            return Status::invalid_argument;
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        const std::uint8_t value =
            static_cast<std::uint8_t>(
                (vbus_force ? AXP517_VBUS_FORCE_DISCHARGE_EN : 0U) |
                (vbus_uvlo ? AXP517_VBUS_UVLO_DISCHARGE_EN : 0U) |
                (vsys_off ? AXP517_VSYS_OFF_DISCHARGE_EN : 0U) |
                ((current_select << 2U) & AXP517_VBUS_DISCHARGE_CURRENT));
        return updateRegisterBits(
            AXP517_REG_COMMON_CFG,
            AXP517_VBUS_FORCE_DISCHARGE_EN |
                AXP517_VBUS_UVLO_DISCHARGE_EN |
                AXP517_VSYS_OFF_DISCHARGE_EN |
                AXP517_VBUS_DISCHARGE_CURRENT,
            value,
            timeout_ms);
    }

    Status Axp517::readModuleEnableStatus(
        Axp517ModuleEnableStatus &status,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint8_t raw{};
        const Status result = readRegister(AXP517_REG_MOD_EN1, raw, timeout_ms);
        if (isError(result))
            return result;

        Axp517ModuleEnableStatus value{};
        value.raw_config = raw;
        value.boost_enabled = (raw & AXP517_BOOST_EN) != 0U;
        value.buck_enabled = (raw & AXP517_BUCK_EN) != 0U;
        value.charger_enabled = (raw & AXP517_CHG_EN) != 0U;
        value.charge_led_enabled = (raw & AXP517_CHGLED_EN) != 0U;
        status = value;
        return Status::ok;
    }

    Status Axp517::setChargeLedEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN1,
            AXP517_CHGLED_EN,
            enabled ? AXP517_CHGLED_EN : 0U,
            timeout_ms);
    }

    Status Axp517::readChargeLedEnabled(bool &enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t module_enable{};
        const Status read_status = readRegister(
            AXP517_REG_MOD_EN1, module_enable, timeout_ms);
        if (isError(read_status))
            return read_status;

        enabled = (module_enable & AXP517_CHGLED_EN) != 0U;
        return Status::ok;
    }

    Status Axp517::setChargeLedOutputType(
        Axp517ChargeLedOutputType type,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        const auto raw_type = static_cast<std::uint8_t>(type);
        if (raw_type > 1U)
            return Status::invalid_argument;

        return updateRegisterBits(
            AXP517_REG_CHGLED_CFG,
            AXP517_CHGLED_OUTPUT_TYPE,
            raw_type != 0U ? AXP517_CHGLED_OUTPUT_TYPE : 0U,
            timeout_ms);
    }

    Status Axp517::readChargeLedOutputType(
        Axp517ChargeLedOutputType &type,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t value{};
        const Status read_status = readRegister(
            AXP517_REG_CHGLED_CFG, value, timeout_ms);
        if (isError(read_status))
            return read_status;

        type = (value & AXP517_CHGLED_OUTPUT_TYPE) != 0U
                   ? Axp517ChargeLedOutputType::push_pull
                   : Axp517ChargeLedOutputType::open_drain;
        return Status::ok;
    }

    Status Axp517::setChargeLedMode(
        Axp517ChargeLedMode mode,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        const auto raw_mode = static_cast<std::uint8_t>(mode);
        if (raw_mode > 3U && raw_mode != 6U)
            return Status::invalid_argument;

        return updateRegisterBits(
            AXP517_REG_CHGLED_CFG,
            AXP517_CHGLED_MODE,
            raw_mode,
            timeout_ms);
    }

    Status Axp517::readChargeLedMode(
        Axp517ChargeLedMode &mode,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t value{};
        const Status read_status = readRegister(
            AXP517_REG_CHGLED_CFG, value, timeout_ms);
        if (isError(read_status))
            return read_status;

        const std::uint8_t raw_mode = value & AXP517_CHGLED_MODE;
        switch (raw_mode)
        {
        case 0:
        case 1:
        case 2:
        case 3:
        case 6:
            mode = static_cast<Axp517ChargeLedMode>(raw_mode);
            break;
        default:
            mode = Axp517ChargeLedMode::unknown;
            break;
        }
        return Status::ok;
    }

    Status Axp517::setChargeLedCfgState(
        Axp517ChargeLedCfgState state,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        const auto raw_state = static_cast<std::uint8_t>(state);
        if (raw_state > 4U)
            return Status::invalid_argument;

        return updateRegisterBits(
            AXP517_REG_CHGLED_CFG,
            AXP517_CHGLED_CFG_STATE,
            static_cast<std::uint8_t>(raw_state << 3U),
            timeout_ms);
    }

    Status Axp517::readChargeLedCfgState(
        Axp517ChargeLedCfgState &state,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t value{};
        const Status read_status = readRegister(
            AXP517_REG_CHGLED_CFG, value, timeout_ms);
        if (isError(read_status))
            return read_status;

        const std::uint8_t raw_state =
            static_cast<std::uint8_t>((value & AXP517_CHGLED_CFG_STATE) >> 3U);
        state = raw_state <= 4U
                    ? static_cast<Axp517ChargeLedCfgState>(raw_state)
                    : Axp517ChargeLedCfgState::unknown;
        return Status::ok;
    }

    Status Axp517::readChargeLedConfig(
        Axp517ChargeLedConfig &config,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t module_enable{};
        Status read_status = readRegister(
            AXP517_REG_MOD_EN1, module_enable, timeout_ms);
        if (isError(read_status))
            return read_status;

        std::uint8_t chgled_cfg{};
        read_status = readRegister(
            AXP517_REG_CHGLED_CFG, chgled_cfg, timeout_ms);
        if (isError(read_status))
            return read_status;

        Axp517ChargeLedConfig value{};
        value.raw_config = chgled_cfg;
        value.enabled = (module_enable & AXP517_CHGLED_EN) != 0U;
        value.output_type = (chgled_cfg & AXP517_CHGLED_OUTPUT_TYPE) != 0U
                                ? Axp517ChargeLedOutputType::push_pull
                                : Axp517ChargeLedOutputType::open_drain;

        const std::uint8_t raw_mode = chgled_cfg & AXP517_CHGLED_MODE;
        switch (raw_mode)
        {
        case 0:
        case 1:
        case 2:
        case 3:
        case 6:
            value.mode = static_cast<Axp517ChargeLedMode>(raw_mode);
            break;
        default:
            value.mode = Axp517ChargeLedMode::unknown;
            break;
        }

        const std::uint8_t raw_state = static_cast<std::uint8_t>(
            (chgled_cfg & AXP517_CHGLED_CFG_STATE) >> 3U);
        value.cfg_state = raw_state <= 4U
                              ? static_cast<Axp517ChargeLedCfgState>(raw_state)
                              : Axp517ChargeLedCfgState::unknown;
        config = value;
        return Status::ok;
    }

    Status Axp517::setBc12DetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN0,
            AXP517_MOD0_BC12_EN,
            enabled ? AXP517_MOD0_BC12_EN : 0U,
            timeout_ms);
    }

    Status Axp517::setTypeCDetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN0,
            AXP517_MOD0_TYPEC_EN,
            enabled ? AXP517_MOD0_TYPEC_EN : 0U,
            timeout_ms);
    }

    Status Axp517::setFuelGaugeEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN0,
            AXP517_MOD0_GAUGE_EN,
            enabled ? AXP517_MOD0_GAUGE_EN : 0U,
            timeout_ms);
    }

    Status Axp517::setFuelGaugeLowFrequency(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_MOD_EN1,
            AXP517_MOD1_GAUGE_LOW_FREQ,
            enabled ? AXP517_MOD1_GAUGE_LOW_FREQ : 0U,
            timeout_ms);
    }

    Status Axp517::setBatteryDetectionEnabled(bool enabled, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_BAT_DET_CTRL, 0x01U, enabled ? 0x01U : 0U, timeout_ms);
    }

    Status Axp517::setAdcChannels(std::uint8_t channels, std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(AXP517_REG_ADC_EN, 0xFFU, channels, timeout_ms);
    }

    Status Axp517::setChargeVoltageMv(
        std::uint16_t millivolts,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        std::uint8_t code{};
        switch (millivolts)
        {
        case 4000:
            code = 0x00;
            break;
        case 4100:
            code = 0x01;
            break;
        case 4200:
            code = 0x02;
            break;
        case 4350:
            code = 0x03;
            break;
        case 4400:
            code = 0x04;
            break;
        case 3800:
            code = 0x05;
            break;
        case 3600:
            code = 0x06;
            break;
        case 5000:
            code = 0x07;
            break;
        default:
            return Status::invalid_argument;
        }

        return updateRegisterBits(AXP517_REG_CV_VOLT, 0x07U, code, timeout_ms);
    }

    Status Axp517::setChargeCurrentMa(
        std::uint16_t milliamps,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (milliamps > 5120U)
            return Status::invalid_argument;

        const std::uint8_t code = static_cast<std::uint8_t>(milliamps / 64U);
        return updateRegisterBits(AXP517_REG_ICC, 0x7FU, code, timeout_ms);
    }

    Status Axp517::setInputCurrentLimitMa(
        std::uint16_t milliamps,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (milliamps < 100U || milliamps > 3250U)
            return Status::invalid_argument;

        const std::uint8_t code = static_cast<std::uint8_t>((milliamps - 100U) / 50U);
        return updateRegisterBits(
            AXP517_REG_IINLIM,
            0xFCU,
            static_cast<std::uint8_t>(code << 2U),
            timeout_ms);
    }

    Status Axp517::setInputVoltageLimitMv(
        std::uint16_t millivolts,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (millivolts < 3600U || millivolts > 16200U)
            return Status::invalid_argument;

        const std::uint16_t raw_code = millivolts == 3600U
                                           ? 0U
                                           : static_cast<std::uint16_t>(
                                                 ((millivolts - 3600U) / 100U) + 1U);
        const std::uint8_t code = static_cast<std::uint8_t>(
            raw_code > 127U ? 127U : raw_code);
        return updateRegisterBits(AXP517_REG_VINDPM, 0x7FU, code, timeout_ms);
    }

    Status Axp517::setMinimumSystemVoltageMv(
        std::uint16_t millivolts,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (millivolts < 1000U || millivolts > 3800U)
            return Status::invalid_argument;

        const std::uint8_t code = static_cast<std::uint8_t>((millivolts - 1000U) / 100U);
        return updateRegisterBits(AXP517_REG_VSYS_MIN, 0x1FU, code, timeout_ms);
    }

    Status Axp517::setPrechargeCurrentMa(
        std::uint16_t milliamps,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (milliamps > 960U)
            return Status::invalid_argument;

        return updateRegisterBits(
            AXP517_REG_IPRECHG_ITRICHG,
            0x0FU,
            static_cast<std::uint8_t>(milliamps / 64U),
            timeout_ms);
    }

    Status Axp517::setTrickleCurrentMa(
        std::uint16_t milliamps,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (milliamps != 0U && (milliamps < 32U || milliamps > 224U))
            return Status::invalid_argument;

        const std::uint8_t code = milliamps == 0U
                                      ? 0U
                                      : static_cast<std::uint8_t>((milliamps / 32U) << 4U);
        return updateRegisterBits(
            AXP517_REG_IPRECHG_ITRICHG, 0x70U, code, timeout_ms);
    }

    Status Axp517::setTerminationCurrentMa(
        std::uint16_t milliamps,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (milliamps > 960U)
            return Status::invalid_argument;

        return updateRegisterBits(
            AXP517_REG_ITERM_CTRL,
            0x0FU,
            static_cast<std::uint8_t>(milliamps / 64U),
            timeout_ms);
    }

    Status Axp517::setChargeTerminationEnabled(
        bool enabled,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return updateRegisterBits(
            AXP517_REG_ITERM_CTRL, 0x10U, enabled ? 0x10U : 0U, timeout_ms);
    }

    Status Axp517::setLowBatteryThresholds(
        std::uint8_t warning_percent,
        std::uint8_t shutdown_percent,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;
        if (warning_percent < 5U || warning_percent > 20U || shutdown_percent > 15U)
            return Status::invalid_argument;

        const std::uint8_t value = static_cast<std::uint8_t>(
            ((warning_percent - 5U) << 4U) | (shutdown_percent & 0x0FU));
        return updateRegisterBits(AXP517_REG_LOW_BAT_WARN, 0xFFU, value, timeout_ms);
    }

    Status Axp517::readPowerStatus(
        Axp517PowerStatus &status,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint8_t raw_status[2]{};
        Status result = readRegisters(
            AXP517_REG_STATUS0, raw_status, sizeof(raw_status), timeout_ms);
        if (isError(result))
            return result;

        std::uint8_t power_status{};
        result = readRegister(AXP517_REG_POWER_STATUS, power_status, timeout_ms);
        if (isError(result))
            return result;

        Axp517PowerStatus value{};
        value.raw_status0 = raw_status[0];
        value.raw_status1 = raw_status[1];
        value.vbus_good = (raw_status[0] & AXP517_VBUS_GOOD) != 0U;
        value.vbus_present = value.vbus_good ||
                             (power_status & AXP517_PD_VBUS_PRESENT) != 0U;
        value.battery_present = (raw_status[0] & AXP517_BAT_PRESENT) != 0U;
        value.batfet_on = (raw_status[0] & AXP517_BATFET_ON) != 0U;
        value.thermal_regulation =
            (raw_status[0] & AXP517_THERMAL_REGULATION) != 0U;
        value.input_current_limited =
            (raw_status[0] & AXP517_CURRENT_LIMIT) != 0U;
        value.system_on = (raw_status[1] & (1U << 4U)) != 0U;
        value.input_voltage_limited = (raw_status[1] & (1U << 3U)) != 0U;

        const std::uint8_t direction = (raw_status[1] >> 5U) & 0x03U;
        value.battery_current_direction = direction <= 2U
                                              ? static_cast<Axp517BatteryCurrentDirection>(direction)
                                              : Axp517BatteryCurrentDirection::unknown;
        const std::uint8_t charge_state = raw_status[1] & 0x07U;
        value.charge_state = charge_state <= 5U
                                 ? static_cast<Axp517ChargeState>(charge_state)
                                 : Axp517ChargeState::unknown;

        status = value;
        return Status::ok;
    }

    Status Axp517::readFaultStatus(
        Axp517FaultStatus &status,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint8_t fault0{};
        Status result = readRegister(AXP517_REG_FAULT0, fault0, timeout_ms);
        if (isError(result))
            return result;

        std::uint8_t fault1{};
        result = readRegister(AXP517_REG_FAULT1, fault1, timeout_ms);
        if (isError(result))
            return result;

        Axp517FaultStatus value{};
        value.raw_fault0 = fault0;
        value.raw_fault1 = fault1;
        value.system_over_voltage = (fault1 & (1U << 3U)) != 0U;
        value.battery_under_voltage = (fault1 & (1U << 2U)) != 0U;

        const std::uint8_t ts_fault = (fault0 >> 4U) & 0x07U;
        switch (ts_fault)
        {
        case 0:
        case 1:
        case 2:
        case 5:
        case 6:
            value.ts_fault = static_cast<Axp517TsFault>(ts_fault);
            break;
        default:
            value.ts_fault = Axp517TsFault::unknown;
            break;
        }

        status = value;
        return Status::ok;
    }

    Status Axp517::clearFaults(
        std::uint8_t fault_mask,
        std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        return writeRegister(
            AXP517_REG_FAULT1,
            static_cast<std::uint8_t>(fault_mask & 0x0CU),
            timeout_ms);
    }

    Status Axp517::readUsbChargerType(
        Axp517UsbChargerType &type,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint8_t value{};
        const Status result = readRegister(AXP517_REG_BC_DETECT, value, timeout_ms);
        if (isError(result))
            return result;

        const std::uint8_t code = (value >> 5U) & 0x07U;
        type = code <= 3U
                   ? static_cast<Axp517UsbChargerType>(code)
                   : Axp517UsbChargerType::unknown;
        return Status::ok;
    }

    Status Axp517::readBatteryPercentage(
        std::uint8_t &percent,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint8_t value{};
        const Status result = readRegister(AXP517_REG_BAT_PERCENT, value, timeout_ms);
        if (isError(result))
            return result;
        if (value > 100U)
            return Status::invalid_data;

        percent = value;
        return Status::ok;
    }

    Status Axp517::readBatteryStateOfHealth(
        std::uint8_t &percent,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint8_t value{};
        const Status result = readRegister(AXP517_REG_BAT_SOH, value, timeout_ms);
        if (isError(result))
            return result;
        if (value > 100U)
            return Status::invalid_data;

        percent = value;
        return Status::ok;
    }

    Status Axp517::readBatteryVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t value{};
        const Status result = readUnsigned14(AXP517_REG_VBAT_H, value, timeout_ms);
        if (isOk(result))
            millivolts = value;
        return result;
    }

    Status Axp517::readVbusVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t raw{};
        const Status result = readUnsigned14(AXP517_REG_VBUS_H, raw, timeout_ms);
        if (isOk(result))
            millivolts = static_cast<std::uint16_t>(raw * 2U);
        return result;
    }

    Status Axp517::readSystemVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t value{};
        const Status result = readSelectedAdc(0x01U, value, timeout_ms);
        if (isOk(result))
            millivolts = value;
        return result;
    }

    Status Axp517::readBatteryCurrentMa(
        std::int16_t &milliamps,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t raw_unsigned{};
        const Status result = readUnsigned16(AXP517_REG_IBAT_H, raw_unsigned, timeout_ms);
        if (isError(result))
            return result;

        const std::int32_t raw = static_cast<std::int16_t>(raw_unsigned);
        milliamps = static_cast<std::int16_t>((raw * 25) / 100);
        return Status::ok;
    }

    Status Axp517::readInputCurrentMa(
        std::uint16_t &milliamps,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t value{};
        const Status result = readUnsigned14(AXP517_REG_IBUS_H, value, timeout_ms);
        if (isOk(result))
            milliamps = value;
        return result;
    }

    Status Axp517::readTsVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t raw{};
        const Status result = readUnsigned14(AXP517_REG_TS_H, raw, timeout_ms);
        if (isOk(result))
            millivolts = static_cast<std::uint16_t>(raw / 2U);
        return result;
    }

    Status Axp517::readDieTemperatureC(
        float &degrees_celsius,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t raw{};
        const Status result = readSelectedAdc(0x00U, raw, timeout_ms);
        if (isOk(result))
            degrees_celsius = (3552.0F - static_cast<float>(raw)) / 1.79F + 25.0F;
        return result;
    }

    Status Axp517::setInterruptsEnabled(
        std::uint32_t mask,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        for (std::uint8_t index = 0; index < 4U; ++index)
        {
            const Status result = writeRegister(
                static_cast<std::uint8_t>(AXP517_REG_IRQ_EN0 + index),
                static_cast<std::uint8_t>((mask >> (index * 8U)) & 0xFFU),
                timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Axp517::enableInterrupts(
        std::uint32_t mask,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        for (std::uint8_t index = 0; index < 4U; ++index)
        {
            const std::uint8_t byte_mask = static_cast<std::uint8_t>(
                (mask >> (index * 8U)) & 0xFFU);
            if (byte_mask == 0U)
                continue;

            const Status result = updateRegisterBits(
                static_cast<std::uint8_t>(AXP517_REG_IRQ_EN0 + index),
                byte_mask,
                byte_mask,
                timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Axp517::disableInterrupts(
        std::uint32_t mask,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        for (std::uint8_t index = 0; index < 4U; ++index)
        {
            const std::uint8_t byte_mask = static_cast<std::uint8_t>(
                (mask >> (index * 8U)) & 0xFFU);
            if (byte_mask == 0U)
                continue;

            const Status result = updateRegisterBits(
                static_cast<std::uint8_t>(AXP517_REG_IRQ_EN0 + index),
                byte_mask,
                0U,
                timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Axp517::readInterruptStatus(
        std::uint32_t &status,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint32_t value{};
        for (std::uint8_t index = 0; index < 4U; ++index)
        {
            std::uint8_t byte{};
            const Status result = readRegister(
                static_cast<std::uint8_t>(AXP517_REG_IRQ_STAT0 + index),
                byte,
                timeout_ms);
            if (isError(result))
                return result;
            value |= static_cast<std::uint32_t>(byte) << (index * 8U);
        }

        status = value;
        return Status::ok;
    }

    Status Axp517::clearInterrupts(
        std::uint32_t mask,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        for (std::uint8_t index = 0; index < 4U; ++index)
        {
            const std::uint8_t byte_mask = static_cast<std::uint8_t>(
                (mask >> (index * 8U)) & 0xFFU);
            if (byte_mask == 0U)
                continue;

            const Status result = writeRegister(
                static_cast<std::uint8_t>(AXP517_REG_IRQ_STAT0 + index),
                byte_mask,
                timeout_ms);
            if (isError(result))
                return result;
        }
        return Status::ok;
    }

    Status Axp517::setPowerStatusAlertEnabled(
        bool enabled,
        std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        const Status mask_status = updateRegisterBits(
            AXP517_REG_PD_ALERT_MASK_L,
            1U << 1U,
            enabled ? (1U << 1U) : 0U,
            timeout_ms);
        if (isError(mask_status))
            return mask_status;

        // PD_ALERT is RW1C. Clear a stale POWER_STATUS event after changing
        // the mask so it cannot keep the shared IRQ asserted.
        return writeRegister(AXP517_REG_PD_ALERT_L, 1U << 1U, timeout_ms);
    }

    Status Axp517::enterShipMode(std::uint32_t timeout_ms) const
    {
        const Status status = checkReady(timeout_ms);
        if (isError(status))
            return status;

        PDL_LOGW("AXP517 entering ship mode");
        return updateRegisterBits(
            AXP517_REG_BATFET_CTRL, 1U << 3U, 1U << 3U, timeout_ms);
    }

    Status Axp517::checkReady(std::uint32_t timeout_ms) const noexcept
    {
        if (!initialized_)
            return Status::not_initialized;
        if (timeout_ms == 0U)
            return Status::invalid_argument;
        return Status::ok;
    }

    Status Axp517::readRegister(
        std::uint8_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms) const
    {
        return readRegisters(address, &value, 1U, timeout_ms);
    }

    Status Axp517::readRegisters(
        std::uint8_t address,
        std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) const
    {
        if (data == nullptr || size == 0U || timeout_ms == 0U)
            return Status::invalid_argument;

        return device_.writeRead(
            &address,
            sizeof(address),
            data,
            size,
            timeout_ms);
    }

    Status Axp517::writeRegister(
        std::uint8_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const
    {
        if (timeout_ms == 0U)
            return Status::invalid_argument;

        const std::uint8_t data[]{address, value};
        return device_.write(data, sizeof(data), timeout_ms);
    }

    Status Axp517::updateRegisterBits(
        std::uint8_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const
    {
        std::uint8_t previous{};
        Status status = readRegister(address, previous, timeout_ms);
        if (isError(status))
            return status;

        const std::uint8_t updated = static_cast<std::uint8_t>(
            (previous & static_cast<std::uint8_t>(~mask)) | (value & mask));
        if (updated == previous)
            return Status::ok;

        return writeRegister(address, updated, timeout_ms);
    }

    Status Axp517::readUnsigned14(
        std::uint8_t address,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const
    {
        std::uint8_t data[2]{};
        const Status status = readRegisters(address, data, sizeof(data), timeout_ms);
        if (isError(status))
            return status;

        value = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(data[0] & 0x3FU) << 8U) | data[1]);
        return Status::ok;
    }

    Status Axp517::readUnsigned16(
        std::uint8_t address,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const
    {
        std::uint8_t data[2]{};
        const Status status = readRegisters(address, data, sizeof(data), timeout_ms);
        if (isError(status))
            return status;

        value = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(data[0]) << 8U) | data[1]);
        return Status::ok;
    }

    Status Axp517::readSelectedAdc(
        std::uint8_t source,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const
    {
        if (source > 0x0FU)
            return Status::invalid_argument;

        const Status status = updateRegisterBits(
            AXP517_REG_ADC_SEL, 0x0FU, source, timeout_ms);
        if (isError(status))
            return status;

        return readUnsigned14(AXP517_REG_ADC_DATA_H, value, timeout_ms);
    }
}
