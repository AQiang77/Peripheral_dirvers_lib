#pragma once

#include <driver/uart.h>
#include <pdl/interfaces/uart_device.hpp>

namespace pdl::esp_idf
{
class UartDevice final : public pdl::UartDevice
{
public:
    struct Config
    {
        uart_port_t port{UART_NUM_1};
        int tx_pin{-1};
        int rx_pin{-1};
        std::uint32_t baudrate{9600};
        int rx_buffer_size{4096};
    };

    explicit UartDevice(const Config &config) noexcept;
    ~UartDevice() override;
    UartDevice(const UartDevice &) = delete;
    UartDevice &operator=(const UartDevice &) = delete;

    [[nodiscard]] Status initialize() override;
    [[nodiscard]] Status deinitialize() override;
    Status read(std::uint8_t *data, std::size_t capacity, std::size_t &received,
                std::uint32_t timeout_ms) override;
    Status write(const std::uint8_t *data, std::size_t size,
                 std::uint32_t timeout_ms) override;
    Status setBaudrate(std::uint32_t baudrate) override;
    std::uint32_t baudrate() const noexcept override;

private:
    Config config_;
    bool initialized_{};
};
}
