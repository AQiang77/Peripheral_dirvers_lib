#pragma once

#include <pdl/interfaces/delay.hpp>

namespace pdl::esp_idf
{
class TaskDelay final : public Delay
{
public:
    void delayMilliseconds(std::uint32_t milliseconds) override;
};
}
