#pragma once

#include <driver/gpio.h>

#include <pdl/core/status.hpp>

namespace pdl::esp_idf
{
class GpioInterrupt
{
public:
    using IsrHandler = void (*)(void *argument);

    struct Config
    {
        gpio_num_t gpio{GPIO_NUM_NC};
        gpio_int_type_t trigger{GPIO_INTR_NEGEDGE};
        bool enable_internal_pullup{false};
        bool enable_internal_pulldown{false};
        int isr_service_flags{};
    };

    GpioInterrupt() = default;
    ~GpioInterrupt();

    GpioInterrupt(const GpioInterrupt &) = delete;
    GpioInterrupt &operator=(const GpioInterrupt &) = delete;

    // The callback runs in interrupt context. It must only call ISR-safe APIs.
    [[nodiscard]] Status initialize(
        const Config &config,
        IsrHandler handler,
        void *argument = nullptr);
    [[nodiscard]] Status deinitialize();

    [[nodiscard]] Status setTrigger(gpio_int_type_t trigger);
    [[nodiscard]] Status enable();
    [[nodiscard]] Status disable();
    [[nodiscard]] Status readLevel(bool &high) const;

    [[nodiscard]] bool isInitialized() const noexcept;
    [[nodiscard]] gpio_num_t gpio() const noexcept;

private:
    void release() noexcept;

    gpio_num_t gpio_{GPIO_NUM_NC};
};
}
