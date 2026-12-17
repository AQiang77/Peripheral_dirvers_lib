#pragma once

#include <cstddef>
#include <cstdint>
#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::charge
{
enum class Axp517ChargeState : std::uint8_t
{
    trickle = 0,
    precharge = 1,
    constant_current = 2,
    constant_voltage = 3,
    complete = 4,
    not_charging = 5,
    unknown = 0xFF,
};

enum class Axp517BatteryCurrentDirection : std::uint8_t
{
    standby = 0,
    charging = 1,
    discharging = 2,
    unknown = 0xFF,
};

enum class Axp517UsbChargerType : std::uint8_t
{
    unknown = 0,
    standard_downstream_port = 1,
    charging_downstream_port = 2,
    dedicated_charging_port = 3,
};

enum class Axp517TsFault : std::uint8_t
{
    normal = 0,
    charge_cold = 1,
    charge_hot = 2,
    work_cold = 5,
    work_hot = 6,
    unknown = 0xFF,
};

// CHGLED output driver type selected by REG30H[7] (AXP517 V1.0).
enum class Axp517ChargeLedOutputType : std::uint8_t
{
    open_drain = 0,
    push_pull = 1,
};

// CHGLED display function selected by REG30H[2:0].
enum class Axp517ChargeLedMode : std::uint8_t
{
    type_a = 0,
    type_b = 1,
    charger_controlled_breathing = 2,
    register_controlled_breathing = 3,
    cfg = 6,
    unknown = 0xFF,
};

// Output state used when Axp517ChargeLedMode::cfg is selected
// (REG30H[5:3]).
enum class Axp517ChargeLedCfgState : std::uint8_t
{
    high_impedance = 0,
    blink_1hz = 1, // 25%/75% duty cycle.
    blink_4hz = 2, // 25%/75% duty cycle.
    drive_low = 3,
    drive_high = 4, // Requires push-pull output.
    unknown = 0xFF,
};

struct Axp517ChargeLedConfig
{
    std::uint8_t raw_config{}; // REG30H, including the breathing-enable bit.
    bool enabled{};
    Axp517ChargeLedOutputType output_type{
        Axp517ChargeLedOutputType::open_drain};
    Axp517ChargeLedMode mode{Axp517ChargeLedMode::unknown};
    Axp517ChargeLedCfgState cfg_state{Axp517ChargeLedCfgState::unknown};
};

// Enable configuration in REG19H; enabled does not imply actively converting.
struct Axp517ModuleEnableStatus
{
    std::uint8_t raw_config{};
    bool boost_enabled{};
    bool buck_enabled{};
    bool charger_enabled{};
    bool charge_led_enabled{};
};

struct Axp517PowerStatus
{
    std::uint8_t raw_status0{};
    std::uint8_t raw_status1{};
    bool vbus_present{};
    bool vbus_good{};
    bool battery_present{};
    bool batfet_on{};
    bool system_on{};
    bool input_voltage_limited{};
    bool thermal_regulation{};
    bool input_current_limited{};
    Axp517BatteryCurrentDirection battery_current_direction{
        Axp517BatteryCurrentDirection::unknown};
    Axp517ChargeState charge_state{Axp517ChargeState::unknown};
};

// Returns true only when the charger input is qualified, current is flowing
// into the battery, and the charger reports an active charging phase.
// Charge-done, not-charging, and attach/detach transition states return false.
[[nodiscard]] bool isBatteryCharging(const Axp517PowerStatus &status) noexcept;

struct Axp517FaultStatus
{
    std::uint8_t raw_fault0{};
    std::uint8_t raw_fault1{};
    Axp517TsFault ts_fault{Axp517TsFault::unknown};
    bool system_over_voltage{};
    bool battery_under_voltage{};
};

class Axp517
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x34;

    static constexpr std::uint8_t adcBatteryVoltage = 1U << 0;
    static constexpr std::uint8_t adcTsVoltage = 1U << 1;
    static constexpr std::uint8_t adcVbusVoltage = 1U << 2;
    static constexpr std::uint8_t adcSystemVoltage = 1U << 3;
    static constexpr std::uint8_t adcDieTemperature = 1U << 4;
    static constexpr std::uint8_t adcBatteryChargeCurrent = 1U << 5;
    static constexpr std::uint8_t adcBatteryDischargeCurrent = 1U << 6;
    static constexpr std::uint8_t adcVbusCurrent = 1U << 7;
    static constexpr std::uint8_t adcAll = 0xFF;

    explicit Axp517(I2cDevice &device) noexcept;

    [[nodiscard]] Status initialize();

    [[nodiscard]] Status deinitialize();

    [[nodiscard]] bool isInitialized() const noexcept;

    // Reads the 16-bit TCPC Vendor ID. The output is unchanged on failure.
    [[nodiscard]] Status readId(
        std::uint16_t &id,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setChargerEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readChargerEnabled(
        bool &enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setBuckEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setBoostEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    // Controls the force-enable bit in REG13H[0], preserving reserved bits.
    // false disables forced enable; reads report this configuration bit,
    // not the actual RBFET state. The output is unchanged on failure.
    [[nodiscard]] Status setRbfetForceEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readRbfetForceEnabled(
        bool &enabled, std::uint32_t timeout_ms = 100) const;
    // Configure the VBUS/VSYS discharge paths. REG10H[3:2] selects
    // 0: 20 mA, 1: 10 mA, 2: 1 mA, 3: 50 uA (AXP517 V1.0 p31).
    [[nodiscard]] Status configureDischarge(
        bool vbus_force,
        bool vbus_uvlo,
        bool vsys_off,
        std::uint8_t current_select = 3U,
        std::uint32_t timeout_ms = 100) const;
    // Reads REG19H without changing the power configuration. Output is
    // unchanged on failure; boost_enabled reports the enable bit only.
    [[nodiscard]] Status readModuleEnableStatus(
        Axp517ModuleEnableStatus &status,
        std::uint32_t timeout_ms = 100) const;
    // CHGLED operations preserve unrelated register bits. All read outputs
    // remain unchanged on failure; reserved mode/state encodings read as unknown.
    [[nodiscard]] Status setChargeLedEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readChargeLedEnabled(
        bool &enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setChargeLedOutputType(
        Axp517ChargeLedOutputType type,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readChargeLedOutputType(
        Axp517ChargeLedOutputType &type,
        std::uint32_t timeout_ms = 100) const;
    // Changes only the display mode, without enabling CHGLED. Breathing
    // waveforms additionally depend on REG32H..REG38H (not configured here).
    [[nodiscard]] Status setChargeLedMode(
        Axp517ChargeLedMode mode, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readChargeLedMode(
        Axp517ChargeLedMode &mode, std::uint32_t timeout_ms = 100) const;
    // Changes only REG30H[5:3]; select cfg mode separately for it to take effect.
    // drive_high produces a high level only with push-pull output selected.
    [[nodiscard]] Status setChargeLedCfgState(
        Axp517ChargeLedCfgState state,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readChargeLedCfgState(
        Axp517ChargeLedCfgState &state,
        std::uint32_t timeout_ms = 100) const;
    // Reads the CHGLED enable bit and the output type, mode and CFG state
    // fields in REG30H. cfg_state only controls the output in cfg mode.
    // The returned state is configuration data; the actual LED waveform is
    // generated by the charger and cannot be sampled through these registers.
    [[nodiscard]] Status readChargeLedConfig(
        Axp517ChargeLedConfig &config,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setBc12DetectionEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setTypeCDetectionEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setFuelGaugeEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setFuelGaugeLowFrequency(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setBatteryDetectionEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setAdcChannels(
        std::uint8_t channels, std::uint32_t timeout_ms = 100) const;

    // Supported charge voltages: 3600, 3800, 4000, 4100, 4200, 4350,
    // 4400, and 5000 mV. Verify the selected value against the battery spec.
    [[nodiscard]] Status setChargeVoltageMv(
        std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
    // Charge current: 0..5120 mA in 64 mA steps, rounded down.
    [[nodiscard]] Status setChargeCurrentMa(
        std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
    // Input current limit: 100..3250 mA in 50 mA steps, rounded down.
    [[nodiscard]] Status setInputCurrentLimitMa(
        std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
    // Input voltage limit: 3600..16200 mV in 100 mV steps.
    [[nodiscard]] Status setInputVoltageLimitMv(
        std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
    // Minimum system voltage: 1000..3800 mV in 100 mV steps, rounded down.
    [[nodiscard]] Status setMinimumSystemVoltageMv(
        std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
    // Precharge and termination currents: 0..960 mA in 64 mA steps.
    [[nodiscard]] Status setPrechargeCurrentMa(
        std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
    // Trickle current: disabled at 0 mA, otherwise 32..224 mA in 32 mA steps.
    [[nodiscard]] Status setTrickleCurrentMa(
        std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setTerminationCurrentMa(
        std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setChargeTerminationEnabled(
        bool enabled, std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status setLowBatteryThresholds(
        std::uint8_t warning_percent,
        std::uint8_t shutdown_percent,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status readPowerStatus(
        Axp517PowerStatus &status,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readFaultStatus(
        Axp517FaultStatus &status,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status clearFaults(
        std::uint8_t fault_mask = 0x0C,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readUsbChargerType(
        Axp517UsbChargerType &type,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status readBatteryPercentage(
        std::uint8_t &percent,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readBatteryStateOfHealth(
        std::uint8_t &percent,
        std::uint32_t timeout_ms = 100) const;
    // Enable the corresponding adc* channel before reading ADC measurements.
    [[nodiscard]] Status readBatteryVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readVbusVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readSystemVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms = 100) const;
    // Positive current means charging; negative current means discharging.
    [[nodiscard]] Status readBatteryCurrentMa(
        std::int16_t &milliamps,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readInputCurrentMa(
        std::uint16_t &milliamps,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readTsVoltageMv(
        std::uint16_t &millivolts,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readDieTemperatureC(
        float &degrees_celsius,
        std::uint32_t timeout_ms = 100) const;

    [[nodiscard]] Status setInterruptsEnabled(
        std::uint32_t mask,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status enableInterrupts(
        std::uint32_t mask,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status disableInterrupts(
        std::uint32_t mask,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readInterruptStatus(
        std::uint32_t &status,
        std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status clearInterrupts(
        std::uint32_t mask = 0xFFFFFFFFU,
        std::uint32_t timeout_ms = 100) const;
    // Controls TCPC PD_ALERT POWER_STATUS (REGB0[1], mask REGB2[1]).
    // Changing the mask also clears a pending POWER_STATUS alert.
    [[nodiscard]] Status setPowerStatusAlertEnabled(
        bool enabled,
        std::uint32_t timeout_ms = 100) const;

    // Cuts off BATFET. The board may immediately power down.
    [[nodiscard]] Status enterShipMode(
        std::uint32_t timeout_ms = 100) const;

private:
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
    [[nodiscard]] Status updateRegisterBits(
        std::uint8_t address,
        std::uint8_t mask,
        std::uint8_t value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readUnsigned14(
        std::uint8_t address,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readUnsigned16(
        std::uint8_t address,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readSelectedAdc(
        std::uint8_t source,
        std::uint16_t &value,
        std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    bool initialized_{false};
};
}
