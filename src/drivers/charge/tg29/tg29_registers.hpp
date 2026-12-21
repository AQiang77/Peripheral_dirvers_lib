#pragma once

#include <cstdint>

namespace pdl::charge::tg29_registers
{
inline constexpr std::uint8_t status0 = 0x00;
inline constexpr std::uint8_t status1 = 0x01;
inline constexpr std::uint8_t bc_detect = 0x05;
inline constexpr std::uint8_t fault = 0x08;
inline constexpr std::uint8_t module_enable0 = 0x0B;
inline constexpr std::uint8_t discharge = 0x10;
inline constexpr std::uint8_t thermal_shutdown = 0x14;
inline constexpr std::uint8_t gauge_reset = 0x18;
inline constexpr std::uint8_t module_enable1 = 0x19;
inline constexpr std::uint8_t watchdog = 0x1A;
inline constexpr std::uint8_t low_battery = 0x1B;
inline constexpr std::uint8_t pwron_status = 0x20;
inline constexpr std::uint8_t pwroff_status = 0x21;
inline constexpr std::uint8_t pwroff_enable = 0x22;
inline constexpr std::uint8_t dcdc_fault_poweroff = 0x23;
inline constexpr std::uint8_t vsys_poweroff = 0x24;
inline constexpr std::uint8_t sleep = 0x25;
inline constexpr std::uint8_t key_levels = 0x26;
inline constexpr std::uint8_t soft_poweroff = 0x27;
inline constexpr std::uint8_t irq_enable0 = 0x40;
inline constexpr std::uint8_t irq_status0 = 0x48;
inline constexpr std::uint8_t ts_config = 0x50;
inline constexpr std::uint8_t button_battery_voltage = 0x6A;
inline constexpr std::uint8_t dcdc_enable = 0x80;
inline constexpr std::uint8_t dcdc_mode = 0x81;
inline constexpr std::uint8_t dcdc_dvm = 0x82;
inline constexpr std::uint8_t dcdc1_voltage = 0x83;
inline constexpr std::uint8_t dcdc2_voltage = 0x84;
inline constexpr std::uint8_t dcdc3_voltage = 0x85;
inline constexpr std::uint8_t dcdc4_voltage = 0x86;
inline constexpr std::uint8_t ldo_enable0 = 0x90;
inline constexpr std::uint8_t ldo_enable1 = 0x91;
inline constexpr std::uint8_t ldo_voltage0 = 0x93;
inline constexpr std::uint8_t cpu_sldo_voltage = 0x9F;
inline constexpr std::uint8_t gauge_parameter = 0xA1;
inline constexpr std::uint8_t gauge_control = 0xA2;
inline constexpr std::uint8_t battery_percentage = 0xA4;
inline constexpr std::uint8_t adc_enable = 0xC0;
inline constexpr std::uint8_t battery_voltage = 0xC4;
inline constexpr std::uint8_t vbus_voltage = 0xC6;
inline constexpr std::uint8_t system_voltage = 0xC8;
inline constexpr std::uint8_t adc_select = 0xCD;
inline constexpr std::uint8_t adc_data = 0xCE;

inline constexpr std::uint8_t status0_vbus_good = 1U << 5U;
inline constexpr std::uint8_t status1_system_on = 1U << 4U;
inline constexpr std::uint8_t fault_vbus_over_voltage = 1U << 5U;
inline constexpr std::uint8_t fault_dcdc_over_voltage = 1U << 4U;
inline constexpr std::uint8_t fault_vsys_over_voltage = 1U << 3U;
inline constexpr std::uint8_t fault_mask = fault_vbus_over_voltage | fault_dcdc_over_voltage |
                                            fault_vsys_over_voltage;
inline constexpr std::uint8_t module0_bc12 = 1U << 4U;
inline constexpr std::uint8_t module0_typec = 1U << 3U;
inline constexpr std::uint8_t module0_gauge = 1U << 2U;
inline constexpr std::uint8_t module1_backup_charge = 1U << 3U;
inline constexpr std::uint8_t module1_watchdog = 1U << 0U;
inline constexpr std::uint8_t watchdog_action_mask = 0x30U;
inline constexpr std::uint8_t watchdog_clear = 1U << 3U;
inline constexpr std::uint8_t watchdog_timeout_mask = 0x07U;
inline constexpr std::uint8_t adc_battery = 1U << 0U;
inline constexpr std::uint8_t adc_ts = 1U << 1U;
inline constexpr std::uint8_t adc_vbus = 1U << 2U;
inline constexpr std::uint8_t adc_system = 1U << 3U;
inline constexpr std::uint8_t adc_die = 1U << 4U;
inline constexpr std::uint8_t adc_vmid = 1U << 6U;
inline constexpr std::uint8_t adc_backup = 1U << 7U;
}
