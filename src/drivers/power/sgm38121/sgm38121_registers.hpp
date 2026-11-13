#pragma once

#include <cstdint>

namespace pdl::power::sgm38121_registers
{
constexpr std::uint8_t chip_revision = 0x00;
constexpr std::uint8_t discharge = 0x02;
constexpr std::uint8_t dvdd1_voltage = 0x03;
constexpr std::uint8_t dvdd2_voltage = 0x04;
constexpr std::uint8_t avdd1_voltage = 0x05;
constexpr std::uint8_t avdd2_voltage = 0x06;
constexpr std::uint8_t function = 0x07;
constexpr std::uint8_t dvdd_sequence = 0x0A;
constexpr std::uint8_t avdd_sequence = 0x0B;
constexpr std::uint8_t enable = 0x0E;
constexpr std::uint8_t sequence_control = 0x0F;

constexpr std::uint8_t channel_mask = 0x0F;
constexpr std::uint8_t manual_discharge = 0x80;
constexpr std::uint8_t wakeup_enable = 0x04;
constexpr std::uint8_t sequence_speed_mask = 0xC0;
constexpr std::uint8_t sequence_state_mask = 0x30;
constexpr std::uint8_t sequence_slot_mask = 0x07;

constexpr std::uint16_t dvdd_base_mv = 504;
constexpr std::uint8_t dvdd_register_minimum = 0x03;
constexpr std::uint8_t dvdd_register_maximum = 0x7D;
constexpr std::uint16_t avdd_base_mv = 1384;
constexpr std::uint8_t avdd_register_minimum = 0x0F;
constexpr std::uint8_t avdd_register_maximum = 0xFF;
constexpr std::uint16_t voltage_step_mv = 8;
}
