#pragma once

#include <cstdint>

// AW21009 V1.3 (Sep 2025), register map and definitions, pp. 19-24.
namespace pdl::led::aw21009_registers
{
inline constexpr std::uint8_t gcr = 0x20;
inline constexpr std::uint8_t br00l = 0x21;
inline constexpr std::uint8_t update = 0x45;
inline constexpr std::uint8_t sl00 = 0x46;
inline constexpr std::uint8_t gccr = 0x58;
inline constexpr std::uint8_t gcr2 = 0x61;
inline constexpr std::uint8_t reset = 0x70;

inline constexpr std::uint8_t chip_id = 0x12;
inline constexpr std::uint8_t chip_enable = 0x01;
inline constexpr std::uint8_t pwm_mask = 0x06;
inline constexpr std::uint8_t pwm_12bit = 0x04;
inline constexpr std::uint8_t mode_mask = 0x0F; // UDMD, SBMD, RGBMD
inline constexpr std::uint8_t fast_brightness = 0x08; // UDMD=10, SL applies directly
}
