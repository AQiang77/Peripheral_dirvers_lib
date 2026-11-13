#pragma once

#include <cstddef>
#include <cstdint>

namespace pdl::display
{
struct Jd9365InitCommand
{
    int command{};
    const void *data{};
    std::size_t data_bytes{};
    std::uint32_t delay_ms{};
};

struct Jd9365InitSequence
{
    const Jd9365InitCommand *commands{};
    std::size_t count{};
};

template <std::size_t N>
constexpr Jd9365InitSequence makeJd9365InitSequence(
    const Jd9365InitCommand (&commands)[N]) noexcept
{
    return {commands, N};
}

// Empty generic fallback. Board packages should pass their own sequence in
// Jd9365Config::init_sequence.
[[nodiscard]] const Jd9365InitSequence &jd9365BoardInitSequence() noexcept;
}
