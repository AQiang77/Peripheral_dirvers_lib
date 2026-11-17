#pragma once

#include <cstddef>
#include <cstdint>

#include <driver/gpio.h>
#include <driver/spi_master.h>

#include <pdl/interfaces/spi_device.hpp>

namespace pdl::esp_idf
{
class SpiBus;

class SpiDevice final : public pdl::SpiDevice
{
public:
    struct Config
    {
        gpio_num_t chip_select{GPIO_NUM_NC};
        std::uint32_t frequency_hz{};
        std::uint8_t mode{};
        int queue_size{1};
        int input_delay_ns{};
        std::uint8_t dummy_bits{};
        std::uint16_t cs_pre_transaction_cycles{};
        std::uint8_t cs_post_transaction_cycles{};
        bool half_duplex{true};
        bool three_wire{};
        bool lsb_first{};
        bool chip_select_active_high{};
        bool disable_automatic_dummy_bits{};
    };

    SpiDevice(
        SpiBus &bus,
        gpio_num_t chip_select,
        std::uint32_t frequency_hz,
        std::uint8_t mode = 0,
        bool half_duplex = true) noexcept;
    SpiDevice(SpiBus &bus, const Config &config) noexcept;
    SpiDevice(spi_host_device_t host, const Config &config) noexcept;
    ~SpiDevice() override;

    SpiDevice(const SpiDevice &) = delete;
    SpiDevice &operator=(const SpiDevice &) = delete;

    [[nodiscard]] Status initialize() override;
    [[nodiscard]] Status deinitialize() override;
    [[nodiscard]] bool isInitialized() const noexcept;

    Status write(
        const std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) override;
    Status read(
        std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) override;
    Status transfer(
        const std::uint8_t *write_data,
        std::uint8_t *read_data,
        std::size_t size,
        std::uint32_t timeout_ms) override;
    Status writeRead(
        const std::uint8_t *write_data,
        std::size_t write_size,
        std::uint8_t *read_data,
        std::size_t read_size,
        std::uint32_t timeout_ms) override;

    [[nodiscard]] spi_device_handle_t nativeHandle() const noexcept;

private:
    [[nodiscard]] Status execute(
        spi_transaction_t &transaction,
        std::uint32_t timeout_ms);

    SpiBus *bus_owner_{};
    spi_host_device_t host_{SPI_HOST_MAX};
    spi_device_handle_t device_{};
    void *transaction_lock_{};
    Config config_{};
};
}
