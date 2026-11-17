#pragma once

#include <cstddef>
#include <cstdint>

namespace pdl::touch::gt911_registers
{
    inline constexpr std::uint16_t configVersion = 0x8047;
    inline constexpr std::uint16_t productId = 0x8140;
    inline constexpr std::uint16_t reportStatus = 0x814E;
    inline constexpr std::uint16_t firstPoint = 0x814F;
    inline constexpr std::uint8_t readyMask = 0x80;
    inline constexpr std::uint8_t countMask = 0x0F;
    inline constexpr std::uint8_t keyMask = 0x10;
    inline constexpr std::size_t pointBytes = 8;
}
