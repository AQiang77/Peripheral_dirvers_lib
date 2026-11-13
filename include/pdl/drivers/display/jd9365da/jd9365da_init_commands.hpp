#pragma once

#include <cstddef>
#include <cstdint>

namespace pdl::display
{
struct Jd9365daInitCommand
{
    std::uint8_t command{};
    std::uint8_t data[16]{};
    std::uint8_t data_bytes{};
    std::uint16_t delay_ms{};
};

struct Jd9365daInitSequence
{
    const Jd9365daInitCommand *commands{};
    std::size_t count{};
};

template <std::size_t N>
constexpr Jd9365daInitSequence makeJd9365daInitSequence(
    const Jd9365daInitCommand (&commands)[N]) noexcept
{
    return {commands, N};
}

// Module-specific, opt-in BOE AV040YNU-N80-1QP01QP1 / JD9365DA-H3 table.
// The BSP supplies the matching timing, lane count, and pixel format.
[[nodiscard]] const Jd9365daInitSequence &jd9365daBoeRoundInitSequence() noexcept;
}
