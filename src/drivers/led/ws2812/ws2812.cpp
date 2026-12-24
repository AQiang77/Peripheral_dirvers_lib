#include <pdl/drivers/led/ws2812/ws2812.hpp>

#include <algorithm>

#include <pdl/core/log.hpp>

namespace
{
std::uint8_t scale(std::uint8_t component, std::uint8_t brightness)
{
    return static_cast<std::uint8_t>((static_cast<unsigned>(component) * brightness + 127U) / 255U);
}

// 8 MHz SPI: ten clocks per 1.25 us bit. The high pulse is 375 ns for
// zero and 750 ns for one. Eight symbols occupy exactly ten bytes.
void encodeComponent(std::uint8_t *&out, std::uint8_t component, std::uint8_t brightness)
{
    const unsigned value = scale(component, brightness);
    std::uint32_t bits{};
    unsigned pending{};
    for (unsigned mask = 0x80; mask != 0; mask >>= 1)
    {
        bits = (bits << 10) | ((value & mask) ? 0b1111110000U : 0b1110000000U);
        pending += 10;
        while (pending >= 8)
        {
            pending -= 8;
            *out++ = static_cast<std::uint8_t>(bits >> pending);
        }
    }
}
}

namespace pdl::led
{
Status Ws2812::initialize(std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0)
        return Status::invalid_argument;

    Status status = output_ ? output_->initialize() : spi_->initialize();
    if (isError(status))
        return status;

    brightness_ = 255;
    std::fill_n(pixels_, count_, Ws2812Color{});
    status = transmit(timeout_ms);
    if (isError(status))
    {
        PDL_LOGE("WS2812 initial frame failed: %s", statusName(status));
        const Status cleanup = output_ ? output_->deinitialize() : spi_->deinitialize();
        if (isError(cleanup))
            PDL_LOGE("WS2812 cleanup failed: %s", statusName(cleanup));
        return status;
    }

    initialized_ = true;
    PDL_LOGI("WS2812 initialized: %u pixels", static_cast<unsigned>(count_));
    return Status::ok;
}

Status Ws2812::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;
    const Status status = output_ ? output_->deinitialize() : spi_->deinitialize();
    if (isOk(status))
    {
        initialized_ = false;
        PDL_LOGI("WS2812 deinitialized");
    }
    return status;
}

Status Ws2812::setBrightness(std::uint8_t brightness)
{
    if (!initialized_)
        return Status::not_initialized;
    brightness_ = brightness;
    return Status::ok;
}

Status Ws2812::setPixel(std::size_t index, Ws2812Color color)
{
    if (!initialized_)
        return Status::not_initialized;
    if (index >= count_)
        return Status::invalid_argument;
    pixels_[index] = color;
    return Status::ok;
}

Status Ws2812::fill(Ws2812Color color)
{
    if (!initialized_)
        return Status::not_initialized;
    std::fill_n(pixels_, count_, color);
    return Status::ok;
}

Status Ws2812::show(std::uint32_t timeout_ms)
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0)
        return Status::invalid_argument;
    return transmit(timeout_ms);
}

Status Ws2812::clear(std::uint32_t timeout_ms)
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0)
        return Status::invalid_argument;
    std::fill_n(pixels_, count_, Ws2812Color{});
    return transmit(timeout_ms);
}

Status Ws2812::transmit(std::uint32_t timeout_ms)
{
    if (output_)
    {
        auto *out = frame_;
        for (std::size_t i = 0; i < count_; ++i)
        {
            *out++ = scale(pixels_[i].green, brightness_);
            *out++ = scale(pixels_[i].red, brightness_);
            *out++ = scale(pixels_[i].blue, brightness_);
        }
        return output_->write(frame_, 3 * count_, timeout_ms);
    }

    // Buffer construction zeroes both reset intervals. Only overwrite GRB.
    auto *out = frame_ + resetBytes;
    for (std::size_t i = 0; i < count_; ++i)
    {
        const auto &pixel = pixels_[i];
        encodeComponent(out, pixel.green, brightness_);
        encodeComponent(out, pixel.red, brightness_);
        encodeComponent(out, pixel.blue, brightness_);
    }
    return spi_->write(frame_, 2 * resetBytes + count_ * bytesPerPixel, timeout_ms);
}
}
