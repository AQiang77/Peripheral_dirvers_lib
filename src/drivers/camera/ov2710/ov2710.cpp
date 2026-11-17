#include <pdl/drivers/camera/ov2710/ov2710.hpp>

#include <array>
#include <cstddef>
#include <iterator>

#include <pdl/core/log.hpp>

#include "ov2710_registers.hpp"

namespace
{
namespace reg = pdl::camera::ov2710_registers;

bool isValidMode(pdl::camera::Ov2710Mode mode) noexcept
{
    using pdl::camera::Ov2710Mode;
    return mode == Ov2710Mode::raw10_1280x720_25fps ||
           mode == Ov2710Mode::raw10_1920x1080_25fps;
}
}

namespace pdl::camera
{
Ov2710::Ov2710(I2cDevice &device, Delay &delay) noexcept
    : device_(device), delay_(delay)
{
}

Status Ov2710::initialize(const Ov2710Config &config)
{
    if (initialized_)
        return Status::already_initialized;
    if (!isValidMode(config.mode) ||
        config.auto_exposure_target < minimumAutoExposureTarget ||
        config.auto_exposure_target > maximumAutoExposureTarget)
    {
        return Status::invalid_argument;
    }

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("OV2710 transport initialization failed: %s", statusName(status));
        return status;
    }
    initialized_ = true;

    const auto fail = [this](Status failure) {
        const Status cleanup_status = device_.deinitialize();
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "OV2710 transport cleanup failed: %s",
                statusName(cleanup_status));
        }
        initialized_ = false;
        configured_ = false;
        streaming_ = false;
        return failure;
    };

    std::uint16_t product_id{};
    status = readProductId(product_id);
    if (isError(status))
        return fail(status);
    if (product_id != expectedProductId)
    {
        PDL_LOGE(
            "Unexpected OV2710 product ID: 0x%04X",
            static_cast<unsigned int>(product_id));
        return fail(Status::device_not_found);
    }

    status = configure(config.mode);
    if (isOk(status) && config.auto_exposure_target != 0x30U)
        status = setAutoExposureTarget(config.auto_exposure_target);
    if (isError(status))
    {
        PDL_LOGE("OV2710 initialization failed: %s", statusName(status));
        return fail(status);
    }

    const Ov2710ModeInfo info = ov2710ModeInfo(config.mode);
    PDL_LOGI(
        "OV2710 initialized: PID=0x%04X, %ux%u RAW10 %u FPS, %u lane at %lu Mbps",
        static_cast<unsigned int>(product_id),
        static_cast<unsigned int>(info.width),
        static_cast<unsigned int>(info.height),
        static_cast<unsigned int>(info.frames_per_second),
        static_cast<unsigned int>(info.mipi_lane_count),
        static_cast<unsigned long>(info.mipi_lane_rate_bps / 1'000'000U));
    return Status::ok;
}

Status Ov2710::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    Status operation_status = Status::ok;
    if (streaming_)
        operation_status = stopStreaming();

    const Status transport_status = device_.deinitialize();
    if (isError(transport_status))
        return transport_status;

    initialized_ = false;
    configured_ = false;
    streaming_ = false;
    PDL_LOGI("OV2710 deinitialized");
    return operation_status;
}

bool Ov2710::isInitialized() const noexcept
{
    return initialized_;
}

bool Ov2710::isConfigured() const noexcept
{
    return configured_;
}

bool Ov2710::isStreaming() const noexcept
{
    return streaming_;
}

Status Ov2710::readProductId(
    std::uint16_t &product_id,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t high{};
    Status status = readRegister(reg::sensor_id_high, high, timeout_ms);
    std::uint8_t low{};
    if (isOk(status))
        status = readRegister(reg::sensor_id_low, low, timeout_ms);
    if (isOk(status))
    {
        product_id = static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(high) << 8U | low);
    }
    return status;
}

Status Ov2710::configure(Ov2710Mode mode, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidMode(mode))
        return Status::invalid_argument;
    if (streaming_)
        return Status::busy;

    const reg::RegisterOperation *sequence{};
    std::size_t operation_count{};
    switch (mode)
    {
    case Ov2710Mode::raw10_1280x720_25fps:
        sequence = reg::mode_1280x720_raw10_25fps;
        operation_count = std::size(reg::mode_1280x720_raw10_25fps);
        break;
    case Ov2710Mode::raw10_1920x1080_25fps:
        sequence = reg::mode_1920x1080_raw10_25fps;
        operation_count = std::size(reg::mode_1920x1080_raw10_25fps);
        break;
    }

    configured_ = false;
    for (std::size_t index = 0; index < operation_count; ++index)
    {
        const auto &operation = sequence[index];
        if (operation.is_delay)
        {
            delay_.delayMilliseconds(operation.value);
            continue;
        }

        const Status status = writeRegister(
            operation.address,
            operation.value,
            timeout_ms);
        if (isError(status))
            return status;
    }

    const Status exposure_status = setAutoExposureTarget(0x30, timeout_ms);
    if (isError(exposure_status))
        return exposure_status;

    configured_ = true;
    streaming_ = false;
    const Ov2710ModeInfo info = ov2710ModeInfo(mode);
    PDL_LOGI(
        "OV2710 configured: %ux%u RAW10 %u FPS",
        static_cast<unsigned int>(info.width),
        static_cast<unsigned int>(info.height),
        static_cast<unsigned int>(info.frames_per_second));
    return Status::ok;
}

Status Ov2710::softwareReset(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    const Status status = writeRegister(
        reg::system_control,
        reg::software_reset,
        timeout_ms);
    if (isError(status))
        return status;

    delay_.delayMilliseconds(5);
    configured_ = false;
    streaming_ = false;
    return Status::ok;
}

Status Ov2710::startStreaming(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!configured_)
        return Status::invalid_data;
    if (streaming_)
        return Status::ok;

    Status status = writeRegister(reg::frame_control_1, 0x00, timeout_ms);
    if (isOk(status))
        status = writeRegister(reg::frame_control_2, 0x00, timeout_ms);
    if (isOk(status))
        status = writeRegister(reg::system_control, reg::stream_on, timeout_ms);
    if (isOk(status))
    {
        streaming_ = true;
        PDL_LOGI("OV2710 stream started");
    }
    return status;
}

Status Ov2710::stopStreaming(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!streaming_)
        return Status::ok;

    Status status = writeRegister(
        reg::system_control,
        reg::stream_off,
        timeout_ms);
    if (isOk(status))
        status = writeRegister(reg::frame_control_1, 0x00, timeout_ms);
    if (isOk(status))
        status = writeRegister(reg::frame_control_2, 0x0F, timeout_ms);
    if (isOk(status))
    {
        streaming_ = false;
        PDL_LOGI("OV2710 stream stopped");
    }
    return status;
}

Status Ov2710::setTestPattern(bool enabled, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : updateRegisterBits(
                     reg::test_pattern,
                     reg::test_pattern_enable,
                     enabled ? reg::test_pattern_enable : 0U,
                     timeout_ms);
}

Status Ov2710::setHorizontalMirror(
    bool enabled,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : updateRegisterBits(
                     reg::image_orientation,
                     reg::horizontal_mirror,
                     enabled ? reg::horizontal_mirror : 0U,
                     timeout_ms);
}

Status Ov2710::setVerticalFlip(
    bool enabled,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : updateRegisterBits(
                     reg::image_orientation,
                     reg::vertical_flip,
                     enabled ? reg::vertical_flip : 0U,
                     timeout_ms);
}

Status Ov2710::setAutoExposureTarget(
    std::uint8_t target,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (target < minimumAutoExposureTarget ||
        target > maximumAutoExposureTarget)
    {
        return Status::invalid_argument;
    }

    const std::uint16_t low =
        static_cast<std::uint16_t>(target) * 23U / 25U;
    const std::uint16_t high =
        static_cast<std::uint16_t>(target) * 27U / 25U;
    const std::uint16_t fast_high = high * 2U > 255U ? 255U : high * 2U;
    const std::uint16_t fast_low = low / 2U;

    const std::array<std::array<std::uint16_t, 2>, 6> values{{
        {0x3A0F, high},
        {0x3A10, low},
        {0x3A1B, static_cast<std::uint16_t>(high + 1U)},
        {0x3A1E, static_cast<std::uint16_t>(low - 1U)},
        {0x3A11, fast_high},
        {0x3A1F, fast_low},
    }};
    for (const auto &entry : values)
    {
        const Status status = writeRegister(
            entry[0],
            static_cast<std::uint8_t>(entry[1]),
            timeout_ms);
        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Ov2710::readStatistics(
    Ov2710Statistics &statistics,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::array<std::uint8_t, 8> value{};
    constexpr std::array<std::uint16_t, 8> addresses{
        reg::red_average,
        reg::green_average,
        reg::blue_average,
        reg::gain_msb,
        reg::gain_lsb,
        reg::exposure_high,
        reg::exposure_middle,
        reg::exposure_low,
    };
    for (std::size_t index = 0; index < addresses.size(); ++index)
    {
        const Status status = readRegister(
            addresses[index],
            value[index],
            timeout_ms);
        if (isError(status))
            return status;
    }

    std::uint16_t gain_x16 = static_cast<std::uint16_t>(
        16U + (value[4] & 0x0FU));
    gain_x16 <<= static_cast<unsigned int>(
        ((value[3] & 0x01U) != 0U ? 1U : 0U) +
        ((value[4] & 0x80U) != 0U ? 1U : 0U) +
        ((value[4] & 0x40U) != 0U ? 1U : 0U) +
        ((value[4] & 0x20U) != 0U ? 1U : 0U) +
        ((value[4] & 0x10U) != 0U ? 1U : 0U));

    Ov2710Statistics result{};
    result.red_average = value[0];
    result.green_average = value[1];
    result.blue_average = value[2];
    result.analog_gain_x16 = gain_x16;
    result.exposure_raw =
        (static_cast<std::uint32_t>(value[5] & 0x0FU) << 16U) |
        (static_cast<std::uint32_t>(value[6]) << 8U) |
        value[7];
    statistics = result;
    return Status::ok;
}

Status Ov2710::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status Ov2710::readRegister(
    std::uint16_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t command[]{
        static_cast<std::uint8_t>(address >> 8U),
        static_cast<std::uint8_t>(address),
    };
    std::uint8_t result{};
    const Status status = device_.writeRead(
        command,
        sizeof(command),
        &result,
        sizeof(result),
        timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Ov2710::writeRegister(
    std::uint16_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t command[]{
        static_cast<std::uint8_t>(address >> 8U),
        static_cast<std::uint8_t>(address),
        value,
    };
    return device_.write(command, sizeof(command), timeout_ms);
}

Status Ov2710::updateRegisterBits(
    std::uint16_t address,
    std::uint8_t mask,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t previous{};
    Status status = readRegister(address, previous, timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t updated = static_cast<std::uint8_t>(
        (previous & static_cast<std::uint8_t>(~mask)) | (value & mask));
    return updated == previous
               ? Status::ok
               : writeRegister(address, updated, timeout_ms);
}
}
