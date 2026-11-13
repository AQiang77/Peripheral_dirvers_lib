#include <pdl/ports/esp_idf/i2c_device.hpp>

#include <pdl/core/log.hpp>
#include <pdl/ports/esp_idf/i2c_bus.hpp>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <limits>

namespace
{
pdl::Status toStatus(esp_err_t error) noexcept
{
    switch (error)
    {
    case ESP_OK:
        return pdl::Status::ok;
    case ESP_ERR_INVALID_ARG:
        return pdl::Status::invalid_argument;
    case ESP_ERR_INVALID_STATE:
        return pdl::Status::not_initialized;
    case ESP_ERR_TIMEOUT:
        return pdl::Status::timeout;
    case ESP_ERR_NO_MEM:
        return pdl::Status::no_memory;
    case ESP_ERR_NOT_FOUND:
        return pdl::Status::device_not_found;
    default:
        return pdl::Status::io_error;
    }
}

bool isValidTimeout(std::uint32_t timeout_ms) noexcept
{
    return timeout_ms > 0 &&
           timeout_ms <= static_cast<std::uint32_t>(std::numeric_limits<int>::max());
}

// ESP-IDF can report INVALID_STATE when a transaction does not complete
// (including NACK). It does not mean that the device handle is uninitialized.
pdl::Status transferStatus(esp_err_t error) noexcept
{
    return error == ESP_ERR_INVALID_STATE ? pdl::Status::io_error : toStatus(error);
}

constexpr int kTransferAttempts = 3;
constexpr std::uint32_t kRecoveryDelayMs = 10;

}

namespace pdl::esp_idf
{
bool I2cDevice::recoverDevice() noexcept
{
    if (bus_ == nullptr)
        return false;

    if (device_ != nullptr)
    {
        (void)i2c_master_bus_rm_device(device_);
        device_ = nullptr;
    }
    (void)i2c_master_bus_reset(bus_);

    i2c_device_config_t config{};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = address_;
    config.scl_speed_hz = frequency_hz_;
    return i2c_master_bus_add_device(bus_, &config, &device_) == ESP_OK &&
           device_ != nullptr;
}

I2cDevice::I2cDevice(
    I2cBus &bus,
    std::uint16_t address,
    std::uint32_t frequency_hz) noexcept
    : I2cDevice(bus.nativeHandle(), address, frequency_hz)
{
}

I2cDevice::I2cDevice(
    i2c_master_bus_handle_t bus,
    std::uint16_t address,
    std::uint32_t frequency_hz) noexcept
    : bus_(bus), address_(address), frequency_hz_(frequency_hz)
{
}

I2cDevice::~I2cDevice()
{
    if (device_ != nullptr)
        i2c_master_bus_rm_device(device_);
}

Status I2cDevice::initialize()
{
    if (device_ != nullptr)
    {
        PDL_LOGW("Cannot initialize I2C device 0x%02X: already initialized",
                static_cast<unsigned int>(address_));
        return Status::already_initialized;
    }
    if (bus_ == nullptr || address_ > 0x7FU || frequency_hz_ == 0)
    {
        PDL_LOGW("Cannot initialize I2C device 0x%02X: invalid configuration",
                static_cast<unsigned int>(address_));
        return Status::invalid_argument;
    }

    i2c_device_config_t config{};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = address_;
    config.scl_speed_hz = frequency_hz_;

    i2c_master_dev_handle_t device = nullptr;
    const Status status = toStatus(i2c_master_bus_add_device(bus_, &config, &device));
    if (isOk(status) && device != nullptr)
    {
        device_ = device;
        PDL_LOGI(
            "I2C device 0x%02X initialized at %lu Hz",
            static_cast<unsigned int>(address_),
            static_cast<unsigned long>(frequency_hz_));
    }
    else if (isOk(status))
    {
        PDL_LOGE("I2C device 0x%02X add returned a null handle",
                 static_cast<unsigned int>(address_));
        return Status::not_initialized;
    }
    else
    {
        PDL_LOGE(
            "I2C device 0x%02X initialization failed: %s",
            static_cast<unsigned int>(address_),
            statusName(status));
    }
    return status;
}

Status I2cDevice::deinitialize()
{
    if (device_ == nullptr)
    {
        PDL_LOGW("Cannot deinitialize I2C device 0x%02X: not initialized",
                static_cast<unsigned int>(address_));
        return Status::not_initialized;
    }

    const esp_err_t error = i2c_master_bus_rm_device(device_);
    if (error == ESP_OK)
        device_ = nullptr;
    const Status status = toStatus(error);
    if (isOk(status))
        PDL_LOGI("I2C device 0x%02X deinitialized",
                 static_cast<unsigned int>(address_));
    else
        PDL_LOGE("I2C device 0x%02X deinitialization failed: %s",
                 static_cast<unsigned int>(address_), statusName(status));
    return status;
}

Status I2cDevice::write(
    const std::uint8_t *data,
    std::size_t size,
    std::uint32_t timeout_ms)
{
    if (device_ == nullptr)
    {
        PDL_LOGW("I2C write to 0x%02X failed: device not initialized",
                static_cast<unsigned int>(address_));
        return Status::not_initialized;
    }
    if (data == nullptr || size == 0 || !isValidTimeout(timeout_ms))
    {
        PDL_LOGW("I2C write to 0x%02X failed: invalid arguments",
                static_cast<unsigned int>(address_));
        return Status::invalid_argument;
    }

    esp_err_t transfer_error = ESP_OK;
    for (int attempt = 0; attempt < kTransferAttempts; ++attempt)
    {
        transfer_error = i2c_master_transmit(
            device_, data, size, static_cast<int>(timeout_ms));
        if (transfer_error != ESP_ERR_INVALID_STATE)
            break;
        (void)recoverDevice();
        vTaskDelay(pdMS_TO_TICKS(kRecoveryDelayMs * static_cast<std::uint32_t>(attempt + 1)));
    }
    const Status status = transferStatus(transfer_error);
    if (isOk(status))
        PDL_LOGD("I2C write to 0x%02X, bytes=%u",
                 static_cast<unsigned int>(address_),
                 static_cast<unsigned int>(size));
    else
        PDL_LOGE("I2C write to 0x%02X failed: %s (%s)",
                 static_cast<unsigned int>(address_), statusName(status),
                 esp_err_to_name(transfer_error));
    return status;
}

Status I2cDevice::read(
    std::uint8_t *data,
    std::size_t size,
    std::uint32_t timeout_ms)
{
    if (device_ == nullptr)
    {
        PDL_LOGW("I2C read from 0x%02X failed: device not initialized",
                static_cast<unsigned int>(address_));
        return Status::not_initialized;
    }
    if (data == nullptr || size == 0 || !isValidTimeout(timeout_ms))
    {
        PDL_LOGW("I2C read from 0x%02X failed: invalid arguments",
                static_cast<unsigned int>(address_));
        return Status::invalid_argument;
    }

    esp_err_t transfer_error = ESP_OK;
    for (int attempt = 0; attempt < kTransferAttempts; ++attempt)
    {
        transfer_error = i2c_master_receive(
            device_, data, size, static_cast<int>(timeout_ms));
        if (transfer_error != ESP_ERR_INVALID_STATE)
            break;
        (void)recoverDevice();
        vTaskDelay(pdMS_TO_TICKS(kRecoveryDelayMs * static_cast<std::uint32_t>(attempt + 1)));
    }
    const Status status = transferStatus(transfer_error);
    if (isOk(status))
        PDL_LOGD("I2C read from 0x%02X, bytes=%u",
                 static_cast<unsigned int>(address_),
                 static_cast<unsigned int>(size));
    else
        PDL_LOGE("I2C read from 0x%02X failed: %s (%s)",
                 static_cast<unsigned int>(address_), statusName(status),
                 esp_err_to_name(transfer_error));
    return status;
}

Status I2cDevice::writeRead(
    const std::uint8_t *write_data,
    std::size_t write_size,
    std::uint8_t *read_data,
    std::size_t read_size,
    std::uint32_t timeout_ms)
{
    if (device_ == nullptr)
    {
        PDL_LOGW("I2C write-read on 0x%02X failed: device not initialized",
                static_cast<unsigned int>(address_));
        return Status::not_initialized;
    }
    if (write_data == nullptr || write_size == 0 || read_data == nullptr ||
        read_size == 0 || !isValidTimeout(timeout_ms))
    {
        PDL_LOGW("I2C write-read on 0x%02X failed: invalid arguments",
                static_cast<unsigned int>(address_));
        return Status::invalid_argument;
    }

    esp_err_t transfer_error = ESP_OK;
    for (int attempt = 0; attempt < kTransferAttempts; ++attempt)
    {
        transfer_error = i2c_master_transmit_receive(
            device_,
            write_data,
            write_size,
            read_data,
            read_size,
            static_cast<int>(timeout_ms));
        if (transfer_error != ESP_ERR_INVALID_STATE)
            break;
        (void)recoverDevice();
        vTaskDelay(pdMS_TO_TICKS(kRecoveryDelayMs * static_cast<std::uint32_t>(attempt + 1)));
    }
    const Status status = transferStatus(transfer_error);
    if (isOk(status))
    {
        PDL_LOGD(
            "I2C write-read on 0x%02X, write=%u, read=%u",
            static_cast<unsigned int>(address_),
            static_cast<unsigned int>(write_size),
            static_cast<unsigned int>(read_size));
    }
    else
    {
        PDL_LOGE("I2C write-read on 0x%02X failed: %s (%s)",
                 static_cast<unsigned int>(address_), statusName(status),
                 esp_err_to_name(transfer_error));
    }
    return status;
}
}
