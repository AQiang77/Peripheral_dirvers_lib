#pragma once

#include <cstdint>

// TI TCA8418, SCPS215G, sections 8.3.1 and 8.6.2.
namespace pdl::keypad_scan::tca8418_registers
{
inline constexpr std::uint8_t config = 0x01;
inline constexpr std::uint8_t keyInterruptEnable = 0x01;
inline constexpr std::uint8_t interruptStatus = 0x02;
inline constexpr std::uint8_t keyInterrupt = 0x01; // W1C
inline constexpr std::uint8_t keyLockEventCount = 0x03;
inline constexpr std::uint8_t eventCountMask = 0x0F;
inline constexpr std::uint8_t keyEventA = 0x04; // Pops the oldest FIFO entry
inline constexpr std::uint8_t pressMask = 0x80;
inline constexpr std::uint8_t codeMask = 0x7F;
inline constexpr std::uint8_t keypadRows = 0x1D;
inline constexpr std::uint8_t keypadColumnsLow = 0x1E;
inline constexpr std::uint8_t keypadColumnsHigh = 0x1F;
inline constexpr std::uint8_t highColumnMask = 0x03;
inline constexpr std::uint16_t columnMask = 0x03FF;
}
