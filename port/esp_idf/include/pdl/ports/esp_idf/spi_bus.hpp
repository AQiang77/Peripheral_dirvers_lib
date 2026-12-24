#pragma once

#include <driver/gpio.h>
#include <driver/spi_master.h>

#include <pdl/core/status.hpp>

namespace pdl::esp_idf
{
class SpiBus
{
public:
    struct Config
    {
        gpio_num_t mosi{GPIO_NUM_NC};
        gpio_num_t miso{GPIO_NUM_NC};
        gpio_num_t sclk{GPIO_NUM_NC};
        gpio_num_t quad_wp{GPIO_NUM_NC};
        gpio_num_t quad_hd{GPIO_NUM_NC};
        spi_host_device_t host{SPI2_HOST};
        spi_dma_chan_t dma_channel{SPI_DMA_CH_AUTO};
        int maximum_transfer_size{};
        int interrupt_flags{};
        bool data_io_default_high{};
        bool allow_power_down{};
        bool mosi_only{}; // Serialize on MOSI without routing SCLK to a GPIO.
    };

    SpiBus() = default;
    ~SpiBus();

    SpiBus(const SpiBus &) = delete;
    SpiBus &operator=(const SpiBus &) = delete;

    [[nodiscard]] Status initialize(
        gpio_num_t mosi,
        gpio_num_t miso,
        gpio_num_t sclk);
    [[nodiscard]] Status initialize(const Config &config);
    [[nodiscard]] Status deinitialize();

    [[nodiscard]] bool isInitialized() const noexcept;
    [[nodiscard]] spi_host_device_t nativeHost() const noexcept;

private:
    spi_host_device_t host_{SPI_HOST_MAX};
};
}
