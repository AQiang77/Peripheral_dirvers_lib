#include <pdl/ports/esp_idf/uart_device.hpp>

#include <climits>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace
{
pdl::Status statusOf(esp_err_t error)
{
    switch (error)
    {
    case ESP_OK: return pdl::Status::ok;
    case ESP_ERR_INVALID_ARG: return pdl::Status::invalid_argument;
    case ESP_ERR_INVALID_STATE: return pdl::Status::busy;
    case ESP_ERR_NO_MEM: return pdl::Status::no_memory;
    case ESP_ERR_TIMEOUT: return pdl::Status::timeout;
    default: return pdl::Status::io_error;
    }
}

bool validTimeout(std::uint32_t ms) { return ms > 0 && ms <= INT_MAX; }
TickType_t ticks(std::uint32_t ms)
{
    // Round up without overflowing the multiplication in pdMS_TO_TICKS.
    return static_cast<TickType_t>((std::uint64_t{ms} * configTICK_RATE_HZ + 999) / 1000);
}
}

namespace pdl::esp_idf
{
UartDevice::UartDevice(const Config &config) noexcept : config_(config) {}
UartDevice::~UartDevice()
{
    if (initialized_) (void)deinitialize();
}

Status UartDevice::initialize()
{
    if (initialized_) return Status::already_initialized;
    if (config_.port < UART_NUM_0 || config_.port >= UART_NUM_MAX ||
        !GPIO_IS_VALID_OUTPUT_GPIO(config_.tx_pin) || !GPIO_IS_VALID_GPIO(config_.rx_pin) ||
        config_.tx_pin == config_.rx_pin || config_.baudrate == 0 || config_.baudrate > INT_MAX ||
        config_.rx_buffer_size <= UART_HW_FIFO_LEN(config_.port)) return Status::invalid_argument;
    if (uart_is_driver_installed(config_.port)) return Status::busy;

    // Install first so an already-owned port is never reconfigured.
    auto error = uart_driver_install(config_.port, config_.rx_buffer_size, 0, 0, nullptr, 0);
    if (error != ESP_OK) return statusOf(error);
    uart_config_t uart{};
    uart.baud_rate = static_cast<int>(config_.baudrate);
    uart.data_bits = UART_DATA_8_BITS;
    uart.parity = UART_PARITY_DISABLE;
    uart.stop_bits = UART_STOP_BITS_1;
    uart.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uart.source_clk = UART_SCLK_DEFAULT;
    error = uart_param_config(config_.port, &uart);
    if (error == ESP_OK)
        error = uart_set_pin(config_.port, config_.tx_pin, config_.rx_pin,
                             UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (error != ESP_OK)
    {
        (void)uart_driver_delete(config_.port);
        return statusOf(error);
    }
    initialized_ = true;
    return Status::ok;
}

Status UartDevice::deinitialize()
{
    if (!initialized_) return Status::not_initialized;
    const auto status = statusOf(uart_driver_delete(config_.port));
    if (isOk(status)) initialized_ = false;
    return status;
}

Status UartDevice::read(std::uint8_t *data, std::size_t capacity, std::size_t &received,
                        std::uint32_t timeout_ms)
{
    received = 0;
    if (!initialized_) return Status::not_initialized;
    if (!data || capacity == 0 || capacity > INT_MAX || !validTimeout(timeout_ms))
        return Status::invalid_argument;
    const int count = uart_read_bytes(config_.port, data, static_cast<std::uint32_t>(capacity), ticks(timeout_ms));
    if (count < 0) return Status::io_error;
    received = static_cast<std::size_t>(count);
    return count == 0 ? Status::timeout : Status::ok;
}

Status UartDevice::write(const std::uint8_t *data, std::size_t size, std::uint32_t timeout_ms)
{
    if (!initialized_) return Status::not_initialized;
    if (!data || size == 0 || size > INT_MAX || !validTimeout(timeout_ms))
        return Status::invalid_argument;
    // No TX ring: uart_tx_chars is nonblocking, keeping the whole operation bounded.
    const auto start = xTaskGetTickCount();
    const auto budget = ticks(timeout_ms);
    std::size_t offset = 0;
    while (offset < size)
    {
        const int sent = uart_tx_chars(config_.port, reinterpret_cast<const char *>(data + offset),
                                       static_cast<std::uint32_t>(size - offset));
        if (sent < 0) return Status::io_error;
        offset += static_cast<std::size_t>(sent);
        if (xTaskGetTickCount() - start >= budget) return Status::timeout;
        if (offset < size) vTaskDelay(1);
    }
    const auto elapsed = xTaskGetTickCount() - start;
    if (elapsed >= budget) return Status::timeout;
    return statusOf(uart_wait_tx_done(config_.port, budget - elapsed));
}

Status UartDevice::setBaudrate(std::uint32_t baudrate)
{
    if (!initialized_) return Status::not_initialized;
    if (baudrate == 0 || baudrate > INT_MAX) return Status::invalid_argument;
    auto status = statusOf(uart_set_baudrate(config_.port, baudrate));
    if (isError(status)) return status;
    config_.baudrate = baudrate;
    return statusOf(uart_flush_input(config_.port));
}

std::uint32_t UartDevice::baudrate() const noexcept { return config_.baudrate; }
}
