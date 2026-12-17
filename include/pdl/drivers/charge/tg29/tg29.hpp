#pragma once

#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::charge
{
    enum class Tg29ChargeState : std::uint8_t
    {
        trickle = 0,
        precharge = 1,
        constant_current = 2,
        constant_voltage = 3,
        complete = 4,
        not_charging = 5,
        unknown = 0xFF,
    };

    enum class Tg29BatteryCurrentDirection : std::uint8_t
    {
        standby = 0,
        charging = 1,
        discharging = 2,
        unknown = 0xFF,
    };

    enum class Tg29UsbChargerType : std::uint8_t
    {
        unknown = 0,
        standard_downstream_port = 1,
        charging_downstream_port = 2,
        dedicated_charging_port = 3,
    };

    enum class Tg29Dcdc : std::uint8_t
    {
        dcdc1 = 0,
        dcdc2 = 1,
        dcdc3 = 2,
    };

    enum class Tg29Ldo : std::uint8_t
    {
        aldo1 = 0,
        aldo2,
        aldo3,
        aldo4,
        bldo1,
        bldo2,
        bldo3,
        bldo4,
        cldo1,
        cldo2,
        cldo3,
        cldo4,
        cpu_sldo,
    };

    enum class Tg29ChargeLedFunction : std::uint8_t
    {
        type_a = 0,
        type_b = 1,
        charger_breathing = 2,
        register_breathing = 3,
        cfg = 6,
    };

    enum class Tg29ChargeLedCfgState : std::uint8_t
    {
        high_impedance = 0,
        blink_1hz = 1,
        blink_4hz = 2,
        drive_low = 3,
    };

    struct Tg29PowerStatus
    {
        std::uint8_t raw_status0{};
        std::uint8_t raw_status1{};
        bool vbus_good{};
        bool batfet_on{};
        bool battery_present{};
        bool battery_active{};
        bool thermal_regulation{};
        bool current_limited{};
        bool system_on{};
        bool input_voltage_limited{};
        Tg29BatteryCurrentDirection battery_current_direction{
            Tg29BatteryCurrentDirection::unknown};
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

    [[nodiscard]] bool isBatteryCharging(const Tg29PowerStatus &status) noexcept;

    class Tg29
    {
    public:
        // The data sheet gives 0x68/0x69 as 8-bit write/read addresses. ESP-IDF
        // transports use the corresponding 7-bit address, 0x34.
        static constexpr std::uint16_t defaultI2cAddress = 0x34;
        static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;

        static constexpr std::uint8_t adcBatteryVoltage = 1U << 0;
        static constexpr std::uint8_t adcTsVoltage = 1U << 1;
        static constexpr std::uint8_t adcVbusVoltage = 1U << 2;
        static constexpr std::uint8_t adcSystemVoltage = 1U << 3;
        static constexpr std::uint8_t adcDieTemperature = 1U << 4;
        static constexpr std::uint8_t adcVmidVoltage = 1U << 6;
        static constexpr std::uint8_t adcBackupVoltage = 1U << 7;
        static constexpr std::uint8_t adcAll = adcBatteryVoltage | adcTsVoltage |
                                               adcVbusVoltage | adcSystemVoltage |
                                               adcDieTemperature | adcVmidVoltage |
                                               adcBackupVoltage;

        explicit Tg29(I2cDevice &device) noexcept;

        [[nodiscard]] Status initialize();
        [[nodiscard]] Status deinitialize();
        [[nodiscard]] bool isInitialized() const noexcept;

        [[nodiscard]] Status setChargerEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readChargerEnabled(bool &enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setFuelGaugeEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBatteryDetectionEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBc12DetectionEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTypeCDetectionEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;

        // Values are quantized down to the nearest supported code.
        [[nodiscard]] Status setChargeVoltageMv(std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setPrechargeCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setTerminationCurrentMa(std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeTerminationEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setInputCurrentLimitMa(std::uint16_t milliamps, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setInputVoltageLimitMv(std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setMinimumSystemVoltageMv(std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setBoostEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setBoostVoltageMv(std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setGreenModeEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setDcdcEnabled(Tg29Dcdc dcdc, bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setDcdcVoltageMv(Tg29Dcdc dcdc, std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setLdoEnabled(Tg29Ldo ldo, bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setLdoVoltageMv(Tg29Ldo ldo, std::uint16_t millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setGpo0(bool high, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setGpo1(bool high, std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setChargeLedEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeLedFunction(Tg29ChargeLedFunction function, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeLedCfgState(Tg29ChargeLedCfgState state, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status setChargeLedBreathingEnabled(bool enabled, std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status readPowerStatus(Tg29PowerStatus &status, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readFaultStatus(Tg29FaultStatus &status, std::uint32_t timeout_ms = 100) const;
        // PMU fault register is W1C; only documented fault bits are accepted.
        [[nodiscard]] Status clearFaults(std::uint8_t mask = 0x3FU, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readUsbChargerType(Tg29UsbChargerType &type, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readBatteryPercentage(std::uint8_t &percent, std::uint32_t timeout_ms = 100) const;

        [[nodiscard]] Status setAdcChannels(std::uint8_t channels, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readBatteryVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readVbusVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readSystemVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readTsVoltageMv(std::uint16_t &millivolts, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readDieTemperatureC(float &degrees_celsius, std::uint32_t timeout_ms = 100) const;

        // IRQ enable/status registers span five bytes, represented little-endian
        // in bits 0..39 (IRQ_EN0/IRQ_STAT0 is the least significant byte).
        [[nodiscard]] Status setInterruptsEnabled(std::uint64_t mask, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status enableInterrupts(std::uint64_t mask, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status disableInterrupts(std::uint64_t mask, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status readInterruptStatus(std::uint64_t &status, std::uint32_t timeout_ms = 100) const;
        [[nodiscard]] Status clearInterrupts(std::uint64_t mask = 0xFFFFFFFFFFULL, std::uint32_t timeout_ms = 100) const;

    private:
        [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
        [[nodiscard]] Status readRegister(std::uint8_t address, std::uint8_t &value, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status readRegisters(std::uint8_t address, std::uint8_t *data, std::size_t size, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status writeRegister(std::uint8_t address, std::uint8_t value, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status updateRegisterBits(std::uint8_t address, std::uint8_t mask, std::uint8_t value, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status readAdc14(std::uint8_t address, std::uint16_t &value, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status readSelectedAdc(std::uint8_t source, std::uint16_t &value, std::uint32_t timeout_ms) const;
        [[nodiscard]] Status setInterruptRegisters(std::uint64_t mask, std::uint8_t base, std::uint32_t timeout_ms) const;

        I2cDevice &device_;
        bool initialized_{};
    };
}
