#pragma once

#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>

namespace pdl
{
class SpiDevice
{
public:
    virtual ~SpiDevice() = default;

    virtual Status initialize() = 0;
    virtual Status deinitialize() = 0;

    virtual Status write(
        const std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) = 0;

    virtual Status read(
        std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) = 0;

    // Simultaneously transmits and receives size bytes in full-duplex mode.
    virtual Status transfer(
        const std::uint8_t *write_data,
        std::uint8_t *read_data,
        std::size_t size,
        std::uint32_t timeout_ms) = 0;

    // Transmits first, then receives while keeping CS active. This operation
    // requires a transport configured for half-duplex mode.
    virtual Status writeRead(
        const std::uint8_t *write_data,
        std::size_t write_size,
        std::uint8_t *read_data,
        std::size_t read_size,
        std::uint32_t timeout_ms) = 0;
};
}
