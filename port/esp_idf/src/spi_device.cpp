#include <pdl/ports/esp_idf/spi_device.hpp>

#include <limits>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <pdl/core/log.hpp>
#include <pdl/ports/esp_idf/spi_bus.hpp>

namespace
{
pdl::Status addDeviceStatus(esp_err_t error) noexcept
{
    switch (error)
    {
    case ESP_OK:
        return pdl::Status::ok;
    case ESP_ERR_INVALID_ARG:
        return pdl::Status::invalid_argument;
    case ESP_ERR_INVALID_STATE:
        return pdl::Status::not_initialized;
    case ESP_ERR_NOT_FOUND:
        return pdl::Status::busy;
    case ESP_ERR_NO_MEM:
        return pdl::Status::no_memory;
    default:
        return pdl::Status::io_error;
    }
}

pdl::Status transactionStatus(esp_err_t error) noexcept
{
    switch (error)
    {
    case ESP_OK:
        return pdl::Status::ok;
    case ESP_ERR_INVALID_ARG:
        return pdl::Status::invalid_argument;
    case ESP_ERR_INVALID_STATE:
        return pdl::Status::busy;
    case ESP_ERR_TIMEOUT:
        return pdl::Status::timeout;
    case ESP_ERR_NO_MEM:
        return pdl::Status::no_memory;
    default:
        return pdl::Status::io_error;
    }
}

bool isValidBufferSize(std::size_t size) noexcept
{
    return size > 0U &&
           size <= std::numeric_limits<std::size_t>::max() / 8U;
}

TickType_t timeoutTicks(std::uint32_t timeout_ms) noexcept
{
    TickType_t ticks = pdMS_TO_TICKS(timeout_ms);
    return ticks == 0 ? 1 : ticks;
}

SemaphoreHandle_t transactionLock(void *lock) noexcept
{
    return static_cast<SemaphoreHandle_t>(lock);
}
}

namespace pdl::esp_idf
{
SpiDevice::SpiDevice(
    SpiBus &bus,
    gpio_num_t chip_select,
    std::uint32_t frequency_hz,
    std::uint8_t mode,
    bool half_duplex) noexcept
    : bus_owner_(&bus)
{
    config_.chip_select = chip_select;
    config_.frequency_hz = frequency_hz;
    config_.mode = mode;
    config_.half_duplex = half_duplex;
}

SpiDevice::SpiDevice(SpiBus &bus, const Config &config) noexcept
    : bus_owner_(&bus), config_(config)
{
}

SpiDevice::SpiDevice(spi_host_device_t host, const Config &config) noexcept
    : host_(host), config_(config)
{
}

SpiDevice::~SpiDevice()
{
    if (device_ != nullptr)
        spi_bus_remove_device(device_);
    if (transaction_lock_ != nullptr)
        vSemaphoreDelete(transactionLock(transaction_lock_));
}

Status SpiDevice::initialize()
{
    if (device_ != nullptr)
        return Status::already_initialized;

    const spi_host_device_t host =
        bus_owner_ != nullptr ? bus_owner_->nativeHost() : host_;
    if (host <= SPI1_HOST || host >= SPI_HOST_MAX)
        return bus_owner_ != nullptr ? Status::not_initialized
                                     : Status::invalid_argument;
    if (config_.frequency_hz == 0U ||
        config_.frequency_hz > static_cast<std::uint32_t>(
                                   std::numeric_limits<int>::max()) ||
        config_.mode > 3U || config_.queue_size <= 0 ||
        config_.input_delay_ns < 0 ||
        config_.cs_pre_transaction_cycles > 16U ||
        config_.cs_post_transaction_cycles > 16U ||
        (!config_.half_duplex && config_.cs_pre_transaction_cycles != 0U) ||
        (config_.chip_select != GPIO_NUM_NC &&
         !GPIO_IS_VALID_OUTPUT_GPIO(config_.chip_select)))
    {
        return Status::invalid_argument;
    }

    if (transaction_lock_ == nullptr)
    {
        transaction_lock_ = xSemaphoreCreateMutex();
        if (transaction_lock_ == nullptr)
            return Status::no_memory;
    }

    spi_device_interface_config_t device_config{};
    device_config.dummy_bits = config_.dummy_bits;
    device_config.mode = config_.mode;
    device_config.cs_ena_pretrans = config_.cs_pre_transaction_cycles;
    device_config.cs_ena_posttrans = config_.cs_post_transaction_cycles;
    device_config.clock_speed_hz = static_cast<int>(config_.frequency_hz);
    device_config.input_delay_ns = config_.input_delay_ns;
    device_config.spics_io_num = config_.chip_select;
    device_config.queue_size = config_.queue_size;
    if (config_.half_duplex)
        device_config.flags |= SPI_DEVICE_HALFDUPLEX;
    if (config_.three_wire)
        device_config.flags |= SPI_DEVICE_3WIRE;
    if (config_.lsb_first)
        device_config.flags |= SPI_DEVICE_BIT_LSBFIRST;
    if (config_.chip_select_active_high)
        device_config.flags |= SPI_DEVICE_POSITIVE_CS;
    if (config_.disable_automatic_dummy_bits)
        device_config.flags |= SPI_DEVICE_NO_DUMMY;

    const Status status = addDeviceStatus(spi_bus_add_device(
        host,
        &device_config,
        &device_));
    if (isOk(status))
    {
        host_ = host;
        PDL_LOGI(
            "SPI device initialized: host=%d, CS=%d, frequency=%lu Hz, mode=%u, %s",
            static_cast<int>(host_),
            static_cast<int>(config_.chip_select),
            static_cast<unsigned long>(config_.frequency_hz),
            static_cast<unsigned int>(config_.mode),
            config_.half_duplex ? "half-duplex" : "full-duplex");
    }
    else
    {
        device_ = nullptr;
        PDL_LOGE("SPI device initialization failed: %s", statusName(status));
    }
    return status;
}

Status SpiDevice::deinitialize()
{
    if (device_ == nullptr)
        return Status::not_initialized;

    SemaphoreHandle_t lock = transactionLock(transaction_lock_);
    if (xSemaphoreTake(lock, portMAX_DELAY) != pdTRUE)
        return Status::internal_error;

    const esp_err_t error = spi_bus_remove_device(device_);
    if (error == ESP_OK)
        device_ = nullptr;
    xSemaphoreGive(lock);

    const Status status = error == ESP_ERR_INVALID_STATE
                              ? Status::not_initialized
                              : transactionStatus(error);
    if (isOk(status))
        PDL_LOGI("SPI device deinitialized");
    else
        PDL_LOGE("SPI device deinitialization failed: %s", statusName(status));
    return status;
}

bool SpiDevice::isInitialized() const noexcept
{
    return device_ != nullptr;
}

Status SpiDevice::write(
    const std::uint8_t *data,
    std::size_t size,
    std::uint32_t timeout_ms)
{
    if (data == nullptr || !isValidBufferSize(size))
        return Status::invalid_argument;

    spi_transaction_t transaction{};
    transaction.length = size * 8U;
    transaction.tx_buffer = data;
    const Status status = execute(transaction, timeout_ms);
    if (isOk(status))
        PDL_LOGD("SPI write complete: bytes=%u", static_cast<unsigned int>(size));
    return status;
}

Status SpiDevice::read(
    std::uint8_t *data,
    std::size_t size,
    std::uint32_t timeout_ms)
{
    if (data == nullptr || !isValidBufferSize(size))
        return Status::invalid_argument;

    spi_transaction_t transaction{};
    if (!config_.half_duplex)
        transaction.length = size * 8U;
    transaction.rxlength = size * 8U;
    transaction.rx_buffer = data;
    const Status status = execute(transaction, timeout_ms);
    if (isOk(status))
        PDL_LOGD("SPI read complete: bytes=%u", static_cast<unsigned int>(size));
    return status;
}

Status SpiDevice::transfer(
    const std::uint8_t *write_data,
    std::uint8_t *read_data,
    std::size_t size,
    std::uint32_t timeout_ms)
{
    if (config_.half_duplex)
        return Status::unsupported;
    if (write_data == nullptr || read_data == nullptr ||
        !isValidBufferSize(size))
    {
        return Status::invalid_argument;
    }

    spi_transaction_t transaction{};
    transaction.length = size * 8U;
    transaction.rxlength = size * 8U;
    transaction.tx_buffer = write_data;
    transaction.rx_buffer = read_data;
    const Status status = execute(transaction, timeout_ms);
    if (isOk(status))
    {
        PDL_LOGD(
            "SPI full-duplex transfer complete: bytes=%u",
            static_cast<unsigned int>(size));
    }
    return status;
}

Status SpiDevice::writeRead(
    const std::uint8_t *write_data,
    std::size_t write_size,
    std::uint8_t *read_data,
    std::size_t read_size,
    std::uint32_t timeout_ms)
{
    if (!config_.half_duplex)
        return Status::unsupported;
    if (write_data == nullptr || read_data == nullptr ||
        !isValidBufferSize(write_size) || !isValidBufferSize(read_size))
    {
        return Status::invalid_argument;
    }

    spi_transaction_t transaction{};
    transaction.length = write_size * 8U;
    transaction.rxlength = read_size * 8U;
    transaction.tx_buffer = write_data;
    transaction.rx_buffer = read_data;
    const Status status = execute(transaction, timeout_ms);
    if (isOk(status))
    {
        PDL_LOGD(
            "SPI half-duplex write-read complete: write=%u, read=%u",
            static_cast<unsigned int>(write_size),
            static_cast<unsigned int>(read_size));
    }
    return status;
}

spi_device_handle_t SpiDevice::nativeHandle() const noexcept
{
    return device_;
}

Status SpiDevice::execute(
    spi_transaction_t &transaction,
    std::uint32_t timeout_ms)
{
    if (device_ == nullptr)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;

    SemaphoreHandle_t lock = transactionLock(transaction_lock_);
    const TickType_t ticks = timeoutTicks(timeout_ms);
    if (xSemaphoreTake(lock, ticks) != pdTRUE)
        return Status::timeout;
    if (device_ == nullptr)
    {
        xSemaphoreGive(lock);
        return Status::not_initialized;
    }

    esp_err_t error = spi_device_queue_trans(device_, &transaction, ticks);
    if (error == ESP_OK)
    {
        spi_transaction_t *completed{};
        error = spi_device_get_trans_result(
            device_,
            &completed,
            portMAX_DELAY);
        if (error == ESP_OK && completed != &transaction)
            error = ESP_FAIL;
    }
    xSemaphoreGive(lock);

    const Status status = transactionStatus(error);
    if (isError(status))
        PDL_LOGE("SPI transaction failed: %s", statusName(status));
    return status;
}
}
