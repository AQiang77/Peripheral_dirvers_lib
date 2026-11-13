#pragma once

#include <cstddef>
#include <cstdint>

namespace pdl::display
{
// The payload is owned by the command entry so board command tables can stay
// constexpr and do not need one separate array per register.
struct Ili9882InitCommand
{
    std::uint8_t command{};
    std::uint8_t data[32]{};
    std::uint8_t data_bytes{};
    std::uint16_t delay_ms{};
};

struct Ili9882InitSequence
{
    const Ili9882InitCommand *commands{};
    std::size_t count{};
};

template <std::size_t N>
constexpr Ili9882InitSequence makeIli9882InitSequence(
    const Ili9882InitCommand (&commands)[N]) noexcept
{
    return {commands, N};
}

// The default table is the HD0549S001/ILI9882 panel table supplied with this
// component. Boards may provide a different table for another module.
[[nodiscard]] const Ili9882InitSequence &ili9882BoardInitSequence() noexcept;
}
