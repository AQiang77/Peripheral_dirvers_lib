#pragma once

#include <cstdint>

namespace pdl::display::co5300::detail
{
    inline constexpr std::uint32_t kWriteCommandOpcode = 0x02U;
    inline constexpr std::uint32_t kReadCommandOpcode = 0x03U;
    inline constexpr std::uint32_t kWriteColorOpcode = 0x32U;

    inline constexpr std::uint8_t kSoftwareReset = 0x01U;
    inline constexpr std::uint8_t kDisplayId = 0x04U;
    inline constexpr std::uint8_t kDisplayOff = 0x28U;
    inline constexpr std::uint8_t kDisplayOn = 0x29U;
    inline constexpr std::uint8_t kColumnAddressSet = 0x2AU;
    inline constexpr std::uint8_t kRowAddressSet = 0x2BU;
    inline constexpr std::uint8_t kMemoryWrite = 0x2CU;
    inline constexpr std::uint8_t kInvertOff = 0x20U;
    inline constexpr std::uint8_t kInvertOn = 0x21U;
    inline constexpr std::uint8_t kMemoryDataAccessControl = 0x36U;
    inline constexpr std::uint8_t kPixelFormat = 0x3AU;

    inline constexpr std::uint8_t kBgrBit = 1U << 3U;
    inline constexpr std::uint8_t kMirrorXBit = 1U << 6U;
    inline constexpr std::uint8_t kMirrorYBit = 1U << 7U;
}
