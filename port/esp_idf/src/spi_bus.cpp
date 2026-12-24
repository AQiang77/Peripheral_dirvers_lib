#include <pdl/ports/esp_idf/spi_bus.hpp>

#include <array>

#include <pdl/core/log.hpp>

namespace
{
pdl::Status initializeStatus(esp_err_t error) noexcept
{
    switch (error)
    {
    case ESP_OK:
        return pdl::Status::ok;
    case ESP_ERR_INVALID_ARG:
        return pdl::Status::invalid_argument;
    case ESP_ERR_INVALID_STATE:
        return pdl::Status::busy;
    case ESP_ERR_NOT_FOUND:
        return pdl::Status::busy;
    case ESP_ERR_NO_MEM:
        return pdl::Status::no_memory;
    default:
        return pdl::Status::io_error;
    }
}

pdl::Status deinitializeStatus(esp_err_t error) noexcept
{
    switch (error)
    {
    case ESP_OK:
        return pdl::Status::ok;
    case ESP_ERR_INVALID_ARG:
        return pdl::Status::invalid_argument;
    case ESP_ERR_INVALID_STATE:
        return pdl::Status::busy;
    default:
        return pdl::Status::io_error;
    }
}

bool isValidInputPin(gpio_num_t pin) noexcept
{
    return pin == GPIO_NUM_NC || GPIO_IS_VALID_GPIO(pin);
}

bool isValidOutputPin(gpio_num_t pin) noexcept
{
    return pin == GPIO_NUM_NC || GPIO_IS_VALID_OUTPUT_GPIO(pin);
}

bool pinsAreUnique(const std::array<gpio_num_t, 5> &pins) noexcept
{
    for (std::size_t first = 0; first < pins.size(); ++first)
    {
        if (pins[first] == GPIO_NUM_NC)
            continue;
        for (std::size_t second = first + 1U; second < pins.size(); ++second)
        {
            if (pins[first] == pins[second])
                return false;
        }
    }
    return true;
}
}

namespace pdl::esp_idf
{
SpiBus::~SpiBus()
{
    if (host_ != SPI_HOST_MAX)
        spi_bus_free(host_);
}

Status SpiBus::initialize(
    gpio_num_t mosi,
    gpio_num_t miso,
    gpio_num_t sclk)
{
    Config config{};
    config.mosi = mosi;
    config.miso = miso;
    config.sclk = sclk;
    return initialize(config);
}

Status SpiBus::initialize(const Config &config)
{
    if (host_ != SPI_HOST_MAX)
        return Status::already_initialized;

    const std::array<gpio_num_t, 5> pins{
        config.mosi,
        config.miso,
        config.sclk,
        config.quad_wp,
        config.quad_hd};
    if (config.host <= SPI1_HOST || config.host >= SPI_HOST_MAX ||
        (config.mosi_only ? (config.sclk != GPIO_NUM_NC || config.miso != GPIO_NUM_NC ||
                             config.quad_wp != GPIO_NUM_NC || config.quad_hd != GPIO_NUM_NC)
                          : config.sclk == GPIO_NUM_NC) ||
        (config.mosi == GPIO_NUM_NC && config.miso == GPIO_NUM_NC) ||
        !isValidOutputPin(config.mosi) || !isValidInputPin(config.miso) ||
        !isValidOutputPin(config.sclk) || !isValidOutputPin(config.quad_wp) ||
        !isValidOutputPin(config.quad_hd) || !pinsAreUnique(pins) ||
        config.maximum_transfer_size < 0 ||
        config.dma_channel < SPI_DMA_DISABLED ||
        config.dma_channel > SPI_DMA_CH_AUTO)
    {
        PDL_LOGW("Cannot initialize SPI bus: invalid configuration");
        return Status::invalid_argument;
    }

    spi_bus_config_t bus_config{};
    bus_config.mosi_io_num = config.mosi;
    bus_config.miso_io_num = config.miso;
    bus_config.sclk_io_num = config.sclk;
    bus_config.quadwp_io_num = config.quad_wp;
    bus_config.quadhd_io_num = config.quad_hd;
    bus_config.data4_io_num = GPIO_NUM_NC;
    bus_config.data5_io_num = GPIO_NUM_NC;
    bus_config.data6_io_num = GPIO_NUM_NC;
    bus_config.data7_io_num = GPIO_NUM_NC;
    bus_config.data_io_default_level = config.data_io_default_high;
    bus_config.max_transfer_sz = config.maximum_transfer_size;
    bus_config.flags = SPICOMMON_BUSFLAG_MASTER;
#ifdef SPICOMMON_BUSFLAG_SLP_ALLOW_PD
    if (config.allow_power_down)
        bus_config.flags |= SPICOMMON_BUSFLAG_SLP_ALLOW_PD;
#else
    if (config.allow_power_down)
        return Status::unsupported;
#endif
    bus_config.intr_flags = config.interrupt_flags;

    PDL_LOGI(
        "Initializing SPI bus: host=%d, MOSI=%d, MISO=%d, SCLK=%d",
        static_cast<int>(config.host),
        static_cast<int>(config.mosi),
        static_cast<int>(config.miso),
        static_cast<int>(config.sclk));

    const Status status = initializeStatus(spi_bus_initialize(
        config.host,
        &bus_config,
        config.dma_channel));
    if (isOk(status))
    {
        host_ = config.host;
        PDL_LOGI("SPI bus initialized on host %d", static_cast<int>(host_));
    }
    else
    {
        PDL_LOGE("SPI bus initialization failed: %s", statusName(status));
    }
    return status;
}

Status SpiBus::deinitialize()
{
    if (host_ == SPI_HOST_MAX)
        return Status::not_initialized;

    const Status status = deinitializeStatus(spi_bus_free(host_));
    if (isOk(status))
    {
        PDL_LOGI("SPI bus deinitialized from host %d", static_cast<int>(host_));
        host_ = SPI_HOST_MAX;
    }
    else
    {
        PDL_LOGE("SPI bus deinitialization failed: %s", statusName(status));
    }
    return status;
}

bool SpiBus::isInitialized() const noexcept
{
    return host_ != SPI_HOST_MAX;
}

spi_host_device_t SpiBus::nativeHost() const noexcept
{
    return host_;
}
}
