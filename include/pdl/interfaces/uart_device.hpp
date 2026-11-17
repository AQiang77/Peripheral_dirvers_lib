#pragma once

#include <cstddef>
#include <cstdint>
#include <pdl/core/status.hpp>

namespace pdl
{
// Task-context byte stream. The owner serializes reads, writes and configuration.
class UartDevice
{
public:
    virtual ~UartDevice() = default;
    virtual Status initialize() = 0;
    virtual Status deinitialize() = 0;
    // May return fewer than capacity bytes. received is zero on timeout/error.
    virtual Status read(std::uint8_t *data, std::size_t capacity,
                        std::size_t &received, std::uint32_t timeout_ms) = 0;
    // Success means every byte has physically left TX, before a baud change.
    virtual Status write(const std::uint8_t *data, std::size_t size,
                         std::uint32_t timeout_ms) = 0;
    // Changes the host UART only and discards buffered RX bytes on success.
    virtual Status setBaudrate(std::uint32_t baudrate) = 0;
    virtual std::uint32_t baudrate() const noexcept = 0;
};
}
