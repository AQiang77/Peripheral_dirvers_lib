#pragma once

#include <cstdint>

namespace pdl
{
class Delay
{
public:
    virtual ~Delay() = default;
    virtual void delayMilliseconds(std::uint32_t milliseconds) = 0;
};
}
