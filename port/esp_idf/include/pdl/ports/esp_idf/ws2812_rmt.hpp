#pragma once

#include <driver/rmt_tx.h>
#include <pdl/drivers/led/ws2812/ws2812.hpp>

namespace pdl::esp_idf
{
class Ws2812Rmt final : public led::Ws2812Output
{
public:
    explicit Ws2812Rmt(gpio_num_t pin) noexcept : pin_(pin) {}
    ~Ws2812Rmt() override;
    Ws2812Rmt(const Ws2812Rmt &) = delete;
    Ws2812Rmt &operator=(const Ws2812Rmt &) = delete;

    [[nodiscard]] Status initialize() override;
    [[nodiscard]] Status deinitialize() override;
    [[nodiscard]] Status write(const std::uint8_t *grb, std::size_t size,
                               std::uint32_t timeout_ms) override;

private:
    gpio_num_t pin_;
    rmt_channel_handle_t channel_{};
    rmt_encoder_handle_t encoder_{};
    bool enabled_{};
};
}
