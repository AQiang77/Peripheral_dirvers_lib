#pragma once

#include <cstdint>

namespace pdl::sensor::bme280_registers
{
inline constexpr std::uint8_t dig_t1 = 0x88;
inline constexpr std::uint8_t dig_h1 = 0xA1;
inline constexpr std::uint8_t dig_h2 = 0xE1;
inline constexpr std::uint8_t chip_id = 0xD0;
inline constexpr std::uint8_t soft_reset = 0xE0;
inline constexpr std::uint8_t control_humidity = 0xF2;
inline constexpr std::uint8_t status = 0xF3;
inline constexpr std::uint8_t control = 0xF4;
inline constexpr std::uint8_t config = 0xF5;
inline constexpr std::uint8_t pressure_data = 0xF7;
inline constexpr std::uint8_t soft_reset_command = 0xB6;
inline constexpr std::uint8_t status_measuring = 0x08;
inline constexpr std::uint8_t status_im_update = 0x01;
}
