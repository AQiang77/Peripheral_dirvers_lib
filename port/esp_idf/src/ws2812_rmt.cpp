#include <pdl/ports/esp_idf/ws2812_rmt.hpp>

#include <climits>
#include <esp_rom_sys.h>
#include <pdl/core/log.hpp>

namespace
{
pdl::Status statusOf(esp_err_t error)
{
    switch (error)
    {
    case ESP_OK: return pdl::Status::ok;
    case ESP_ERR_NO_MEM: return pdl::Status::no_memory;
    case ESP_ERR_NOT_FOUND: return pdl::Status::busy;
    case ESP_ERR_INVALID_ARG: return pdl::Status::invalid_argument;
    case ESP_ERR_NOT_SUPPORTED: return pdl::Status::unsupported;
    case ESP_ERR_TIMEOUT: return pdl::Status::timeout;
    default: return pdl::Status::io_error;
    }
}
}

namespace pdl::esp_idf
{
Ws2812Rmt::~Ws2812Rmt()
{
    if (channel_)
        (void)deinitialize();
}

Status Ws2812Rmt::initialize()
{
    if (channel_)
        return Status::already_initialized;
    rmt_tx_channel_config_t tx{};
    tx.gpio_num = pin_;
    tx.clk_src = RMT_CLK_SRC_DEFAULT;
    tx.resolution_hz = 40'000'000;
    tx.trans_queue_depth = 1;
#if SOC_RMT_SUPPORT_DMA
    tx.flags.with_dma = true;
    tx.mem_block_symbols = 256;
#else
    tx.mem_block_symbols = 64;
#endif
    auto error = rmt_new_tx_channel(&tx, &channel_);
    if (error != ESP_OK)
        return statusOf(error);

    // 25 ns per tick, 1.25 us per bit. High for 325 ns (0) or 700 ns (1).
    rmt_bytes_encoder_config_t bytes{};
    bytes.bit0.level0 = 1;
    bytes.bit0.duration0 = 13;
    bytes.bit0.duration1 = 37;
    bytes.bit1.level0 = 1;
    bytes.bit1.duration0 = 28;
    bytes.bit1.duration1 = 22;
    bytes.flags.msb_first = true;
    error = rmt_new_bytes_encoder(&bytes, &encoder_);
    if (error == ESP_OK)
        error = rmt_enable(channel_);
    if (error != ESP_OK)
    {
        (void)deinitialize();
        return statusOf(error);
    }
    enabled_ = true;
    esp_rom_delay_us(300);
    PDL_LOGI("WS2812 RMT ready on GPIO%d", static_cast<int>(pin_));
    return Status::ok;
}

Status Ws2812Rmt::deinitialize()
{
    if (!channel_)
        return Status::not_initialized;
    if (enabled_)
    {
        const auto error = rmt_disable(channel_);
        if (error != ESP_OK)
            return statusOf(error);
        enabled_ = false;
    }
    if (encoder_)
    {
        const auto error = rmt_del_encoder(encoder_);
        if (error != ESP_OK)
            return statusOf(error);
        encoder_ = nullptr;
    }
    const auto error = rmt_del_channel(channel_);
    if (error == ESP_OK)
        channel_ = nullptr;
    return statusOf(error);
}

Status Ws2812Rmt::write(const std::uint8_t *grb, std::size_t size, std::uint32_t timeout_ms)
{
    if (!enabled_)
        return Status::not_initialized;
    if (!grb || !size || size % 3 || !timeout_ms || timeout_ms > INT_MAX)
        return Status::invalid_argument;

    rmt_transmit_config_t config{}; // Idle low after the last bit.
    auto error = rmt_transmit(channel_, encoder_, grb, size, &config);
    if (error != ESP_OK)
        return statusOf(error);
    error = rmt_tx_wait_all_done(channel_, static_cast<int>(timeout_ms));
    if (error == ESP_ERR_TIMEOUT)
    {
        // Keep the caller's frame alive until the hardware releases it.
        (void)rmt_tx_wait_all_done(channel_, -1);
    }
    esp_rom_delay_us(300);
    return statusOf(error);
}
}
