#pragma once

#include <cstdint>

// Fields verified against the supplied Espressif esp_eth_phy_ip101.c (2025).
namespace pdl::eth::ip101::registers
{
inline constexpr std::uint32_t page_control = 0x14;
inline constexpr std::uint32_t page_mask = 0x1F;
inline constexpr std::uint32_t status_page = 16;
inline constexpr std::uint32_t specific_status = 0x1E;
inline constexpr std::uint32_t link_up = 1U << 8;
inline constexpr std::uint32_t operation_mode_mask = 0x07;
inline constexpr std::uint32_t partner_ability = 0x05;
inline constexpr std::uint32_t symmetric_pause = 1U << 10;
inline constexpr std::uint32_t oui = 0x90C3;
inline constexpr std::uint8_t model = 0x05;
inline constexpr std::int32_t reset_assert_us = 10000;
inline constexpr std::int32_t post_reset_ms = 10;
}
