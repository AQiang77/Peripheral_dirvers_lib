#pragma once

#include <cstddef>
#include <cstdint>

namespace pdl::display
{
struct Co5300InitCommand
{
    std::uint8_t command{};
    std::uint8_t data[16]{};
    std::uint8_t data_bytes{};
    std::uint16_t delay_ms{};
};

struct Co5300InitSequence
{
    const Co5300InitCommand *commands{};
    std::size_t count{};
};

template <std::size_t N>
constexpr Co5300InitSequence makeCo5300InitSequence(
    const Co5300InitCommand (&commands)[N]) noexcept
{
    return {commands, N};
}

// Opt-in sequence from the supplied esp_lcd_co5300.c reference driver.
// The visible window and reset timing remain board/panel responsibilities.
[[nodiscard]] const Co5300InitSequence &co5300DefaultInitSequence() noexcept;
}
