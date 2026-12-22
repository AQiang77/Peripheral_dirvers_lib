#pragma once

#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::charge
{
    enum class Tg29Dcdc : std::uint8_t { dcdc1 = 0, dcdc2, dcdc3, dcdc4 };

    enum class Tg29Ldo : std::uint8_t
    {
        aldo1 = 0, aldo2, aldo3, aldo4, bldo1, bldo2, bldo3, bldo4,
        cldo1, cldo2, cldo3, cldo4, cpu_sldo,
    };

    enum class Tg29DcdcMode : std::uint8_t { auto_pfm_pwm = 0, forced_pwm = 1 };
    enum class Tg29DcdcSpreadRange : std::uint8_t { khz_50 = 0, khz_100 = 1 };
    enum class Tg29DcdcDvmRamp : std::uint8_t { step_15_625_us = 0, step_31_250_us = 1 };
    enum class Tg29WatchdogTimeout : std::uint8_t
    {
        seconds_1 = 0, seconds_2, seconds_4, seconds_8,
        seconds_16, seconds_32, seconds_64, seconds_128,
    };
    enum class Tg29WatchdogAction : std::uint8_t
    {
        irq_only = 0, irq_and_register_reset = 1,
        register_reset_and_pwrok_low = 2, restart = 3,
    };
    enum class Tg29TsCurrentSourceMode : std::uint8_t
    {
        off = 0, enabled_with_adc = 1, enabled_with_adc_alt = 2, always_on = 3,
    };
    enum class Tg29TsCurrent : std::uint8_t { ua_20 = 0, ua_40, ua_50, ua_60 };
    enum class Tg29WakeupVoltageMode : std::uint8_t
    {
        default_voltage = 0, voltage_before_sleep = 1,
    };
    enum class Tg29IrqLevel : std::uint8_t
    {
        seconds_1 = 0, seconds_1_5, seconds_2, seconds_2_5,
    };
    enum class Tg29PowerKeyLevel : std::uint8_t
    {
        seconds_4 = 0, seconds_6, seconds_8, seconds_10,
    };
    enum class Tg29PowerOnLevel : std::uint8_t
    {
        milliseconds_128 = 0, milliseconds_512, seconds_1, seconds_2,
    };
    enum class Tg29BackupBatteryTerminationVoltage : std::uint8_t
    {
        mv_2600 = 0, mv_2700, mv_2800, mv_2900, mv_3000, mv_3100, mv_3200, mv_3300,
    };

    enum class Tg29BatteryCurrentDirection : std::uint8_t
    {
        standby,
        charging,
        discharging,
        unknown,
    };

    enum class Tg29ChargeState : std::uint8_t
    {
        trickle,
        precharge,
        constant_current,
        constant_voltage,
        complete,
        not_charging,
        unknown,
    };

    enum class Tg29ChargeVoltage : std::uint8_t
    {
        mv_4000,
        mv_4100,
        mv_4200,
        mv_4350,
        mv_4400,
        mv_5000 = 7,
    };

    enum class Tg29ThermalRegulationLevel : std::uint8_t { c_60, c_80, c_100, c_120 };
    enum class Tg29PrechargeSafetyTimer : std::uint8_t
    {
        minutes_40,
        minutes_50,
        minutes_60,
        minutes_70,
    };
    enum class Tg29FastChargeSafetyTimer : std::uint8_t
    {
        hours_5,
        hours_8,
        hours_12,
        hours_20,
    };

    enum class Tg29BcDetectResult : std::uint8_t
    {
        unknown,
        sdp,
        cdp,
        dcp,
    };

    enum class Tg29JeitaCurrentRatio : std::uint8_t
    {
        percent_100,
        percent_50,
        percent_25,
    };

    enum class Tg29BoostDisableThreshold : std::uint8_t
    {
        mv_2400,
        mv_2600,
        mv_2800,
        mv_3000,
    };

    enum class Tg29BoostCurrentLimit : std::uint8_t
    {
        ma_500,
        ma_900,
        ma_1500,
        disabled,
    };

    enum class Tg29ChargeLedMode : std::uint8_t
    {
        type_a,
        type_b,
        charger_breathing,
        register_breathing,
        register_controlled = 6,
    };

    enum class Tg29ChargeLedOutput : std::uint8_t
    {
        high_impedance,
        low_high_25_percent_1hz,
        low_high_25_percent_4hz,
        low,
    };

    enum class Tg29PowerOnSequence : std::uint8_t
    {
        sequence_0,
        sequence_1,
        sequence_2,
        disabled,
    };

    enum class Tg29ThermalShutdownLevel : std::uint8_t
    {
        c_115 = 0,
        c_125 = 1,
        c_135 = 2,
    };

    struct Tg29PowerStatus
    {
        std::uint8_t raw_status0{};
        std::uint8_t raw_status1{};
        bool vbus_good{};
        bool batfet_open{};
        // Compatibility alias. The datasheet names this bit BATFET state,
        // where one means open.
        bool batfet_on{};
        bool battery_present{};
        bool battery_active{};
        bool thermal_regulation{};
        bool current_limited{};
        bool input_voltage_limited{};
        bool system_on{};
        Tg29BatteryCurrentDirection battery_current_direction{Tg29BatteryCurrentDirection::unknown};
        Tg29ChargeState charge_state{Tg29ChargeState::unknown};
    };

    struct Tg29FaultStatus
    {
        std::uint8_t raw{};
        bool vbus_over_voltage{};
        bool dcdc_over_voltage{};
        bool vsys_over_voltage{};
        bool battery_under_voltage{};
        bool battery_over_temperature{};
        bool battery_under_temperature{};
    };

    struct Tg29ChargeSettings
    {
        bool charger_enabled{};
        std::uint16_t charge_current_ma{};
        std::uint16_t precharge_current_ma{};
        std::uint16_t termination_current_ma{};
        bool termination_enabled{};
        bool termination_during_dpm_enabled{};
        Tg29ChargeVoltage charge_voltage{Tg29ChargeVoltage::mv_4200};
        Tg29ThermalRegulationLevel thermal_regulation{Tg29ThermalRegulationLevel::c_100};
        bool precharge_timer_enabled{};
        Tg29PrechargeSafetyTimer precharge_timer{Tg29PrechargeSafetyTimer::minutes_50};
        bool fast_charge_timer_enabled{};
        Tg29FastChargeSafetyTimer fast_charge_timer{Tg29FastChargeSafetyTimer::hours_12};
        bool safety_timer_slow_during_dpm{};
        bool battery_detection_enabled{};
        bool battery_temperature_monitoring_enabled{};
        bool jeita_enabled{};
    };

    struct Tg29PowerOnCause
    {
        std::uint8_t raw{};
        bool vbus_inserted{};
        bool irq_pin{};
        bool power_key{};
    };

    struct Tg29PowerOffCause
    {
        std::uint8_t raw{};
        bool die_over_temperature{};
        bool dcdc_over_voltage{};
        bool dcdc_under_voltage{};
        bool ldo_over_current{};
        bool vsys_under_voltage{};
        bool software{};
        bool power_key{};
    };

    class Tg29
    {
    public:
        // TG29 V1.0 specifies a 7-bit TWSI address of 0x34.
        static constexpr std::uint16_t defaultI2cAddress = 0x34;
        static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
        // The charger data sheet defines DCDC1..DCDC3. dcdc4 remains in the
        // enum for source compatibility with the older DCDC-only data sheet,
        // but returns Status::unsupported on this driver.
        static constexpr bool chargerDatasheetHasDcdc4 = false;

        // TG29's backup-button-battery charger is a fixed 100 uA linear charger.
        // Only the charger enable bit and termination voltage are configurable.
        static constexpr std::uint16_t backupBatteryChargeCurrentUa = 100U;
        static constexpr std::uint8_t faultAll = 0x3FU;

        static constexpr std::uint8_t adcBatteryVoltage = 1U << 0U;
        static constexpr std::uint8_t adcTsVoltage = 1U << 1U;
        static constexpr std::uint8_t adcVbusVoltage = 1U << 2U;
        static constexpr std::uint8_t adcSystemVoltage = 1U << 3U;
        static constexpr std::uint8_t adcDieTemperature = 1U << 4U;
        static constexpr std::uint8_t adcVmidVoltage = 1U << 6U;
        static constexpr std::uint8_t adcBackupVoltage = 1U << 7U;
        static constexpr std::uint8_t adcAll = adcBatteryVoltage | adcTsVoltage |
                                               adcVbusVoltage | adcSystemVoltage |
                                               adcDieTemperature | adcVmidVoltage |
                                               adcBackupVoltage;

        // Bits are little-endian across IRQ_EN0..IRQ_EN4 and IRQ_STAT0..IRQ_STAT4.
        static constexpr std::uint32_t irqSocWarning = 1U << 7U;
        static constexpr std::uint32_t irqSocShutdown = 1U << 6U;
        static constexpr std::uint32_t irqGaugeNewSoc = 1U << 4U;
        static constexpr std::uint32_t irqVbusOverVoltage = 1U << 1U;
        static constexpr std::uint32_t irqVbusFault = 1U << 0U;
        static constexpr std::uint32_t irqPowerOnShortPress = 1U << 11U;
        static constexpr std::uint32_t irqPowerOnLongPress = 1U << 10U;
        static constexpr std::uint32_t irqPowerOnNegativeEdge = 1U << 9U;
        static constexpr std::uint32_t irqPowerOnPositiveEdge = 1U << 8U;
        static constexpr std::uint32_t irqWatchdogExpire = 1U << 23U;
        static constexpr std::uint32_t irqLdoOverCurrent = 1U << 22U;
        static constexpr std::uint32_t irqDieOverTemperature = 1U << 18U;
        // Valid bits in 0x40..0x44 / 0x48..0x4C, excluding reserved bits.
        static constexpr std::uint64_t irqAll = 0x60DFFFFFD7ULL;
        static constexpr std::uint64_t irqBoostOverVoltage = 1ULL << 2U;
        static constexpr std::uint64_t irqVbusInsert = 1ULL << 15U;
        static constexpr std::uint64_t irqVbusRemove = 1ULL << 14U;
        static constexpr std::uint64_t irqBatteryInsert = 1ULL << 13U;
        static constexpr std::uint64_t irqBatteryRemove = 1ULL << 12U;
        static constexpr std::uint64_t irqBatfetOverCurrent = 1ULL << 21U;
        static constexpr std::uint64_t irqChargeDone = 1ULL << 20U;
        static constexpr std::uint64_t irqChargeStart = 1ULL << 19U;
        static constexpr std::uint64_t irqChargeSafetyTimerExpire = 1ULL << 17U;
        static constexpr std::uint64_t irqBatteryOverVoltage = 1ULL << 16U;
        static constexpr std::uint64_t irqBc12DetectFinished = 1ULL << 31U;
        static constexpr std::uint64_t irqBc12ResultChange = 1ULL << 30U;
        static constexpr std::uint64_t irqBatteryChargeOverTemperature = 1ULL << 27U;
        static constexpr std::uint64_t irqBatteryChargeUnderTemperature = 1ULL << 26U;
        static constexpr std::uint64_t irqBatteryTemperatureQuit = 1ULL << 28U;
        static constexpr std::uint64_t irqBatteryWorkOverTemperature = 1ULL << 25U;
        static constexpr std::uint64_t irqBatteryWorkUnderTemperature = 1ULL << 24U;
        static constexpr std::uint64_t irqTypeCDeviceRemoved = 1ULL << 38U;
        static constexpr std::uint64_t irqTypeCDetectFinished = 1ULL << 37U;

        static constexpr std::uint32_t autoSleepDcdc1 = 1U << 0U;
        static constexpr std::uint32_t autoSleepDcdc2 = 1U << 1U;
        static constexpr std::uint32_t autoSleepDcdc3 = 1U << 2U;
        static constexpr std::uint32_t autoSleepAldo1 = 1U << 4U;
        static constexpr std::uint32_t autoSleepAldo2 = 1U << 5U;
        static constexpr std::uint32_t autoSleepAldo3 = 1U << 6U;
        static constexpr std::uint32_t autoSleepAldo4 = 1U << 7U;
        static constexpr std::uint32_t autoSleepBldo1 = 1U << 8U;
        static constexpr std::uint32_t autoSleepBldo2 = 1U << 9U;
        static constexpr std::uint32_t autoSleepBldo3 = 1U << 10U;
        static constexpr std::uint32_t autoSleepBldo4 = 1U << 11U;
        static constexpr std::uint32_t autoSleepCldo1 = 1U << 12U;
        static constexpr std::uint32_t autoSleepCldo2 = 1U << 13U;
        static constexpr std::uint32_t autoSleepCldo3 = 1U << 14U;
        static constexpr std::uint32_t autoSleepCldo4 = 1U << 15U;
        static constexpr std::uint32_t autoSleepCpuSldo = 1U << 16U;
        static constexpr std::uint32_t autoSleepGreenMode = 1U << 17U;
        static constexpr std::uint32_t autoSleepAll = 0x3FFF7U;

        explicit Tg29(I2cDevice &device) noexcept;

        [[nodiscard]] Status initialize();
        [[nodiscard]] Status deinitialize();
        [[nodiscard]] bool isInitialized() const noexcept;

        [[nodiscard]] Status setFuelGaugeEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status resetFuelGauge(bool resetParameters = false,
                                            std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFuelGaugeThresholds(std::uint8_t warning_percent,
                                                    std::uint8_t shutdown_percent,
                                                    std::uint32_t timeout_ms = 100) const;
        /// Enable the fixed 100 uA backup-button-battery linear charger.
        [[nodiscard]] Status setBackupBatteryChargingEnabled(bool enabled,
                                                              std::uint32_t timeout_ms = 100) const;
        /// Configure the backup-button-battery charge termination voltage.
        [[nodiscard]] Status setBackupBatteryTerminationVoltage(
            Tg29BackupBatteryTerminationVoltage voltage, std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setChargerEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeCurrentMa(std::uint16_t milliamps,
                                                std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPrechargeCurrentMa(std::uint16_t milliamps,
                                                   std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTerminationCurrentMa(std::uint16_t milliamps,
                                                     std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeTerminationEnabled(bool enabled,
                                                         std::uint32_t timeout_ms = 100) const;
        /// Keep current termination active while DPM or thermal regulation is active.
        [[nodiscard]] Status setChargeTerminationDuringDpmEnabled(
            bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeVoltage(Tg29ChargeVoltage voltage,
                                              std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setThermalRegulationLevel(Tg29ThermalRegulationLevel level,
                                                       std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPrechargeSafetyTimerEnabled(bool enabled,
                                                            std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPrechargeSafetyTimer(Tg29PrechargeSafetyTimer timer,
                                                     std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFastChargeSafetyTimerEnabled(bool enabled,
                                                             std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFastChargeSafetyTimer(Tg29FastChargeSafetyTimer timer,
                                                      std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setSafetyTimerSlowDuringDpm(bool enabled,
                                                         std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBatteryDetectionEnabled(bool enabled,
                                                        std::uint32_t timeout_ms = 100) const;
        /// Select TS as the battery-temperature input used by the charger.
        [[nodiscard]] Status setBatteryTemperatureMonitoringEnabled(
            bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setJeitaEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setInputVoltageLimitMv(std::uint16_t millivolts,
                                                    std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setInputCurrentLimitMa(std::uint16_t milliamps,
                                                    std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readInputVoltageLimitMv(std::uint16_t &millivolts,
                                                     std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readInputCurrentLimitMa(std::uint16_t &milliamps,
                                                     std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readChargeSettings(Tg29ChargeSettings &settings,
                                                std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTsLowToNormalHysteresisMv(std::uint16_t millivolts,
                                                         std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTsHighToNormalHysteresisMv(std::uint16_t millivolts,
                                                          std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTsChargeLowTemperatureThresholdMv(
            std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTsChargeHighTemperatureThresholdMv(
            std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTsWorkLowTemperatureThresholdMv(
            std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTsWorkHighTemperatureThresholdMv(
            std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setJeitaCoolCurrentRatio(Tg29JeitaCurrentRatio ratio,
                                                      std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setJeitaWarmCurrentRatio(Tg29JeitaCurrentRatio ratio,
                                                      std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setJeitaCoolTemperatureMv(std::uint16_t millivolts,
                                                       std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setJeitaWarmTemperatureMv(std::uint16_t millivolts,
                                                       std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBc12DetectionEnabled(bool enabled,
                                                     std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readBc12DetectionResult(Tg29BcDetectResult &result,
                                                     std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBoostEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBoostVoltageMv(std::uint16_t millivolts,
                                               std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBoostDisableThreshold(Tg29BoostDisableThreshold threshold,
                                                      std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBoostCurrentLimit(Tg29BoostCurrentLimit limit,
                                                  std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setGreenModeEnabled(bool enabled,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setAutoSleepEnabled(bool enabled,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setAutoSleepRailMap(std::uint32_t rail_mask,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFastPowerOnEnabled(bool enabled,
                                                   std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFastWakeupEnabled(bool enabled,
                                                  std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFastPowerOnSequence(Tg29Dcdc dcdc,
                                                    Tg29PowerOnSequence sequence,
                                                    std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFastPowerOnSequence(Tg29Ldo ldo,
                                                    Tg29PowerOnSequence sequence,
                                                    std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeLedMode(Tg29ChargeLedMode mode,
                                              std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeLedOutput(Tg29ChargeLedOutput output,
                                                std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeLedBreathingEnabled(bool enabled,
                                                          std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setDcdcEnabled(Tg29Dcdc dcdc, bool enabled,
                                            std::uint32_t timeout_ms = 100) const;
        // DCDC1: 500-1540 mV, DCDC2: 500-3400 mV, DCDC3: 500-1840 mV,
        // DCDC4: 1000-3400 mV. Values are quantized down to the nearest code.
        [[nodiscard]] Status setDcdcVoltageMv(Tg29Dcdc dcdc, std::uint16_t millivolts,
                                              std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcMode(Tg29Dcdc dcdc, Tg29DcdcMode mode,
                                         std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcDvmEnabled(Tg29Dcdc dcdc, bool enabled,
                                               std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcDvmRamp(Tg29DcdcDvmRamp ramp,
                                            std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcFrequencySpreadEnabled(bool enabled,
                                                           std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcFrequencySpreadRange(Tg29DcdcSpreadRange range,
                                                         std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setLdoEnabled(Tg29Ldo ldo, bool enabled,
                                           std::uint32_t timeout_ms = 100) const;
        // A/B/C LDOs support 500-3500 mV in 100 mV steps. CPU_SLDO supports
        // 500-1400 mV in 50 mV steps. Values are quantized down.
        [[nodiscard]] Status setLdoVoltageMv(Tg29Ldo ldo, std::uint16_t millivolts,
                                             std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setInternalOffDischargeEnabled(bool enabled,
                                                            std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setThermalShutdownEnabled(bool enabled,
                                                       std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setThermalShutdownLevel(Tg29ThermalShutdownLevel level,
                                                     std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setSleepEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status wakeup(std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setWakeupVoltageMode(Tg29WakeupVoltageMode mode,
                                                   std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setIrqWakeupEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        // These commands can immediately remove power from the host system.
        [[nodiscard]] Status softPowerOff(std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status restart(std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setLongPressPowerOffEnabled(bool enabled,
                                                         std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setLongPressPowerOffRestarts(bool enabled,
                                                          std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPwrokRestartEnabled(bool enabled,
                                                    std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setLdoOverCurrentPowerOffEnabled(bool enabled,
                                                              std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcUnderVoltagePowerOffEnabled(Tg29Dcdc dcdc, bool enabled,
                                                                std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcOverVoltagePowerOffEnabled(bool enabled,
                                                               std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setVsysPowerOffThresholdMv(std::uint16_t millivolts,
                                                        std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPowerOffSequenceEnabled(bool enabled,
                                                        std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPwrokCheckEnabled(bool enabled,
                                                  std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPowerOffDelayEnabled(bool enabled,
                                                     std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setIrqLevel(Tg29IrqLevel level, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPowerOffKeyLevel(Tg29PowerKeyLevel level,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPowerOnKeyLevel(Tg29PowerOnLevel level,
                                                std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readPowerOnCause(Tg29PowerOnCause &cause,
                                              std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readPowerOffCause(Tg29PowerOffCause &cause,
                                               std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setWatchdogEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setWatchdogTimeout(Tg29WatchdogTimeout timeout,
                                                std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setWatchdogAction(Tg29WatchdogAction action,
                                               std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status clearWatchdog(std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status configureTsCurrentSource(Tg29TsCurrentSourceMode mode,
                                                       Tg29TsCurrent current,
                                                       std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status readPowerStatus(Tg29PowerStatus &status,
                                             std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readFaultStatus(Tg29FaultStatus &status,
                                              std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status clearFaults(std::uint8_t mask = faultAll,
                                         std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readBatteryPercentage(std::uint8_t &percent,
                                                   std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setAdcChannels(std::uint8_t channels,
                                            std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readBatteryVoltageMv(std::uint16_t &millivolts,
                                                  std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readVbusVoltageMv(std::uint16_t &millivolts,
                                               std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readSystemVoltageMv(std::uint16_t &millivolts,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readTsVoltageMv(std::uint16_t &millivolts,
                                             std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readDieTemperatureC(float &degrees_celsius,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readVmidVoltageMv(std::uint16_t &millivolts,
                                               std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readBackupVoltageMv(std::uint16_t &millivolts,
                                                 std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setInterruptsEnabled(std::uint64_t mask,
                                                  std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status enableInterrupts(std::uint64_t mask,
                                               std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status disableInterrupts(std::uint64_t mask,
                                                std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readInterruptsEnabled(std::uint64_t &mask,
                                                   std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readInterruptsEnabled(std::uint32_t &mask,
                                                   std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readInterruptStatus(std::uint64_t &status,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readInterruptStatus(std::uint32_t &status,
                                                 std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status clearInterrupts(std::uint64_t mask = irqAll,
                                             std::uint32_t timeout_ms = 100) const;

    private:
        [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
        [[nodiscard]] Status readRegister(std::uint8_t address, std::uint8_t &value,
                                          std::uint32_t timeout_ms) const;
        [[nodiscard]] Status readRegisters(std::uint8_t address, std::uint8_t *data,
                                           std::size_t size, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status writeRegister(std::uint8_t address, std::uint8_t value,
                                           std::uint32_t timeout_ms) const;
        [[nodiscard]] Status updateRegisterBits(std::uint8_t address, std::uint8_t mask,
                                                std::uint8_t value, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status readAdc14(std::uint8_t address, std::uint16_t &value,
                                       std::uint32_t timeout_ms) const;
        [[nodiscard]] Status readSelectedAdc(std::uint8_t source, std::uint16_t &value,
                                             std::uint32_t timeout_ms) const;
        [[nodiscard]] Status setInterruptRegisters(std::uint64_t mask, std::uint8_t base,
                                                   std::uint32_t timeout_ms) const;
        [[nodiscard]] Status readInterruptRegisters(std::uint8_t base, std::uint64_t &value,
                                                    std::uint32_t timeout_ms) const;

        I2cDevice &device_;
        bool initialized_{};
    };
}
