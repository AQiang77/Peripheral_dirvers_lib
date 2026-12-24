#pragma once

#include <cstdint>

namespace pdl::adc::ads1115_registers
{
inline constexpr std::uint8_t conversion = 0x00;
inline constexpr std::uint8_t config = 0x01;
inline constexpr std::uint8_t low_threshold = 0x02;
inline constexpr std::uint8_t high_threshold = 0x03;

inline constexpr std::uint16_t config_os = 1U << 15U;
inline constexpr std::uint16_t config_mux_mask = 0x7000U;
inline constexpr std::uint16_t config_pga_mask = 0x0E00U;
inline constexpr std::uint16_t config_mode = 1U << 8U;
inline constexpr std::uint16_t config_data_rate_mask = 0x00E0U;
inline constexpr std::uint16_t config_comp_mode = 1U << 4U;
inline constexpr std::uint16_t config_comp_pol = 1U << 3U;
inline constexpr std::uint16_t config_comp_latch = 1U << 2U;
inline constexpr std::uint16_t config_comp_queue_mask = 0x0003U;
}
