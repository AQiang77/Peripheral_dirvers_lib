#pragma once

#include <cstddef>
#include <cstdint>

namespace pdl::display
{
struct St7796InitCommand
{
    std::uint8_t command{};
    std::uint8_t data[16]{};
    std::uint8_t data_bytes{};
    std::uint16_t delay_ms{};
};

struct St7796InitSequence
{
    const St7796InitCommand *commands{};
    std::size_t count{};
};

template <std::size_t N>
constexpr St7796InitSequence makeSt7796InitSequence(
    const St7796InitCommand (&commands)[N]) noexcept
{
    return {commands, N};
}

// Opt-in module profile from the T-Connection-P4-Pro PlatformIO reference.
// Visible window: columns 49..270, rows 0..479. See the driver README for
// the reference's malformed B9 command and the COLMOD override policy.
[[nodiscard]] const St7796InitSequence &st7796TConnection222x480InitSequence() noexcept;
}
