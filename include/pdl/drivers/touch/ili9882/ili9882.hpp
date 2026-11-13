#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::touch
{
enum class Ili9882State : std::uint8_t
{
    working,
    sleeping,
    low_power,
    work = working,
    sleep = sleeping,
};

using Ili9882PowerState = Ili9882State;
using Ili9882TouchState = Ili9882State;

struct Ili9882TouchPoint
{
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint8_t strength{};
};

struct Ili9882TouchData
{
    static constexpr std::size_t maximumPoints = 10;

    std::uint8_t finger_count{};
    std::array<Ili9882TouchPoint, maximumPoints> points{};
};

class Ili9882Touch
{
public:
    static constexpr std::uint16_t defaultI2cAddress = 0x41;
    static constexpr std::uint32_t defaultI2cFrequencyHz = 400000;
    static constexpr std::uint16_t expectedChipId = 0x9882;

    explicit Ili9882Touch(I2cDevice &device) noexcept;

    // Protocol/firmware queries must succeed; ICE chip-ID probing is best effort
    // because some production firmware rejects debug-mode commands.
    [[nodiscard]] Status initialize(bool perform_software_reset = true,
                                    std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize() noexcept;
    [[nodiscard]] bool isInitialized() const noexcept;

    [[nodiscard]] Status setState(Ili9882State state,
                                   std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status setPowerState(Ili9882State state,
                                       std::uint32_t timeout_ms = 100)
    {
        return setState(state, timeout_ms);
    }
    [[nodiscard]] Ili9882State state() const noexcept;

    [[nodiscard]] Status softReset(std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status readChipId(std::array<std::uint8_t, 2> &id,
                                    std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readFirmwareVersion(std::array<std::uint8_t, 8> &version,
                                             std::uint32_t timeout_ms = 100) const;
    [[nodiscard]] Status readResolution(std::uint16_t &x_resolution,
                                        std::uint16_t &y_resolution,
                                        std::uint32_t timeout_ms = 100) const;
    // A successful read with finger_count == 0 means no active touch.
    [[nodiscard]] Status readTouchData(Ili9882TouchData &data,
                                       std::uint32_t timeout_ms = 100) const;

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status commandRead(std::uint8_t command, std::uint8_t *response,
                                     std::size_t response_size,
                                     std::uint32_t timeout_ms,
                                     bool send_preamble = true) const;
    [[nodiscard]] Status sendSleepCommand(std::uint8_t value,
                                          std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    bool initialized_{};
    Ili9882State state_{Ili9882State::working};
    std::array<std::uint8_t, 2> chip_id_{};
    std::array<std::uint8_t, 8> firmware_version_{};
    std::uint16_t raw_x_max_{2048};
    std::uint16_t raw_y_max_{2048};
    std::uint16_t x_resolution_{720};
    std::uint16_t y_resolution_{1440};
    mutable bool coordinates_are_pixels_{};
    std::uint32_t core_version_{};
    std::uint8_t report_resolution_{};
    std::uint8_t packet_length_{43};
};
}
