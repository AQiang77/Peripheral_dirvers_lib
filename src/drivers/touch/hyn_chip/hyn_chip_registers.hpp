#pragma once

#include <cstddef>
#include <cstdint>

// Protocol evidence: supplied Hynitron V2.10 20241111 hyn_cst*.c sources.
// These are command bytes (MSB first), including payload where indicated.
namespace pdl::touch::hyn_chip_registers
{
inline constexpr std::uint16_t report = 0xD000;
inline constexpr std::uint16_t reportContinuation = 0xD007;
inline constexpr std::uint16_t enterInfo = 0xD101;
inline constexpr std::uint16_t info = 0xD1F4;
inline constexpr std::uint16_t info3240 = 0xD204;
inline constexpr std::uint16_t normal = 0xD109;
inline constexpr std::uint16_t softReset226se = 0xD10B;
inline constexpr std::uint16_t gesture = 0xD104;
inline constexpr std::uint16_t lowPower92xx = 0xD107;
inline constexpr std::uint16_t deepSleep = 0xD105;
inline constexpr std::uint16_t gestureData = 0xD04C;
inline constexpr std::uint16_t esd = 0xD040;
inline constexpr std::uint16_t unlock92xx = 0xD11E;
inline constexpr std::uint16_t unlockStatus92xx = 0x0002;
inline constexpr std::uint32_t ack = 0xD000AB;
inline constexpr std::uint32_t gestureEnable = 0xD04C80;
inline constexpr std::uint32_t wideAck = 0xD00002AB;
inline constexpr std::uint32_t wideUnlock = 0xD0000400;
inline constexpr std::uint32_t wideNormal = 0xD0000000;
inline constexpr std::uint32_t wideGestureDisable = 0xD0000C00;
inline constexpr std::uint32_t wideStart = 0xD0000100;
inline constexpr std::uint32_t wideGesture = 0xD0000C01;
inline constexpr std::uint32_t wideLowPower = 0xD00004AB;
inline constexpr std::uint32_t wideSleep = 0xD00022AB;
inline constexpr std::uint32_t report66xx = 0xD0070000;
inline constexpr std::uint32_t report36xxes = 0xD0050000;
inline constexpr std::uint32_t info66xx = 0xD0030000;
inline constexpr std::uint32_t info36xxes = 0xD0010000;
inline constexpr std::uint32_t esd66xx = 0xD0040400;
inline constexpr std::uint32_t esd36xxes = 0xD0190000;
inline constexpr std::uint32_t proximity36xxes = 0xD004B000;
inline constexpr std::uint8_t reportSmall = 0x00;
inline constexpr std::uint8_t info7xx = 0xA6;
inline constexpr std::uint8_t info8xxT = 0xA7;
inline constexpr std::uint8_t gesture7xx = 0xD3;
inline constexpr std::uint16_t normal7xx = 0xFE00;
inline constexpr std::uint16_t gestureEnable7xx = 0xD001;
inline constexpr std::uint16_t sleep7xx = 0xA503;
inline constexpr std::uint16_t gestureEnable8xxT = 0xE501;
inline constexpr std::uint16_t sleep8xxT = 0xE503;
inline constexpr std::uint16_t proximity7xx = 0xB000;
inline constexpr std::uint8_t marker = 0xAB;
inline constexpr std::size_t pointBytes = 5;
}
