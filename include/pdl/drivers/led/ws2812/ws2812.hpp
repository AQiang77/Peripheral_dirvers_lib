#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

#include <pdl/interfaces/spi_device.hpp>

namespace pdl::led
{
// Synchronous GRB transport, MSB first, including the reset low time.
class Ws2812Output
{
public:
    virtual ~Ws2812Output() = default;
    virtual Status initialize() = 0;
    virtual Status deinitialize() = 0;
    virtual Status write(const std::uint8_t *grb, std::size_t size, std::uint32_t timeout_ms) = 0;
};

struct Ws2812Color
{
    std::uint8_t red{};
    std::uint8_t green{};
    std::uint8_t blue{};
};

class Ws2812
{
public:
    // Dedicated MOSI to DIN, idle low, mode 0, MSB first, no CS or dummy bits.
    // The SPI bus must support a single write of Buffer<N>::frameSize bytes.
    static constexpr std::uint32_t spiFrequencyHz = 8000000;
    static constexpr std::size_t resetBytes = 300; // 300 us low at each end
    static constexpr std::size_t bytesPerPixel = 30;

    // Caller-owned storage. Prefer static DMA-capable RAM for large strips.
    template<std::size_t N>
    struct Buffer
    {
        static_assert(N > 0, "A strip needs at least one pixel");
        static_assert(N <= (std::numeric_limits<std::size_t>::max() / 8 - 2 * resetBytes)
                               / bytesPerPixel, "SPI bit length exceeds size_t");
        static constexpr std::size_t frameSize = 2 * resetBytes + N * bytesPerPixel;

    private:
        friend class Ws2812;
        Ws2812Color pixels[N]{};
        alignas(4) std::uint8_t frame[frameSize]{};
    };

    template<std::size_t N>
    struct PulseBuffer
    {
        static_assert(N > 0, "A strip needs at least one pixel");
    private:
        friend class Ws2812;
        Ws2812Color pixels[N]{};
        std::uint8_t frame[3 * N]{};
    };

    // Both dependencies must outlive the driver. Serialize calls externally.
    template<std::size_t N>
    Ws2812(SpiDevice &device, Buffer<N> &buffer) noexcept
        : spi_(&device), pixels_(buffer.pixels), frame_(buffer.frame), count_(N) {}
    template<std::size_t N>
    Ws2812(Ws2812Output &output, PulseBuffer<N> &buffer) noexcept
        : output_(&output), pixels_(buffer.pixels), frame_(buffer.frame), count_(N) {}
    Ws2812(const Ws2812 &) = delete;
    Ws2812 &operator=(const Ws2812 &) = delete;

    // Initialization sends black at full brightness. There is no readback.
    // Call clear() before deinitialize() to blank the strip on shutdown.
    [[nodiscard]] Status initialize(std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
    [[nodiscard]] std::size_t pixelCount() const noexcept { return count_; }
    [[nodiscard]] std::uint8_t brightness() const noexcept { return brightness_; }

    // Buffered operations. Index starts at zero. Scaling is rounded to the
    // nearest integer (component * brightness / 255) only during show().
    [[nodiscard]] Status setBrightness(std::uint8_t brightness);
    [[nodiscard]] Status setPixel(std::size_t index, Ws2812Color color);
    [[nodiscard]] Status setPixel(
        std::size_t index, std::uint8_t red, std::uint8_t green, std::uint8_t blue)
    {
        return setPixel(index, {red, green, blue});
    }
    [[nodiscard]] Status fill(Ws2812Color color);
    [[nodiscard]] Status fill(std::uint8_t red, std::uint8_t green, std::uint8_t blue)
    {
        return fill({red, green, blue});
    }

    // Synchronous transfers, for task context. The ESP-IDF SPI adapter
    // limits queue admission time, then waits for DMA to finish. clear() clears the
    // buffer, so show() can retry the black frame after a transfer failure.
    [[nodiscard]] Status show(std::uint32_t timeout_ms = 100);
    [[nodiscard]] Status clear(std::uint32_t timeout_ms = 100);

private:
    [[nodiscard]] Status transmit(std::uint32_t timeout_ms);

    SpiDevice *spi_{};
    Ws2812Output *output_{};
    Ws2812Color *pixels_;
    std::uint8_t *frame_;
    std::size_t count_;
    std::uint8_t brightness_{255};
    bool initialized_{};
};
}
