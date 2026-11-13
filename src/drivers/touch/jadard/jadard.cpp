#include <pdl/drivers/touch/jadard/jadard.hpp>

#include <array>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <pdl/core/log.hpp>

namespace
{
constexpr std::uint32_t kChipIdAddress = 0x40008076;
constexpr std::uint32_t kTouchDataAddress = 0x20011120;
constexpr std::uint32_t kSoftwareResetAddress = 0x40008004;
constexpr std::uint32_t kPowerOnResetAddress = 0x40008081;
constexpr std::uint32_t kFirmwareVersionAddress = 0x20000F1C;
constexpr std::uint32_t kResolutionAddress = 0x20000904;

constexpr std::size_t kTouchHeaderBytes = 3;
constexpr std::size_t kTouchPointBytes = 5;
constexpr std::size_t kTouchReportBytes =
    kTouchHeaderBytes +
    pdl::touch::JadardTouchData::maximumPoints * kTouchPointBytes;

void encodeAddress(std::uint32_t address, std::uint8_t *output) noexcept
{
    output[0] = static_cast<std::uint8_t>(address >> 24U);
    output[1] = static_cast<std::uint8_t>(address >> 16U);
    output[2] = static_cast<std::uint8_t>(address >> 8U);
    output[3] = static_cast<std::uint8_t>(address);
}
}

namespace pdl::touch
{
JadardTouch::JadardTouch(I2cDevice &device) noexcept
    : device_(device)
{
}

Status JadardTouch::initialize(bool perform_software_reset)
{
    if (initialized_)
        return Status::already_initialized;

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Jadard transport initialization failed: %s", statusName(status));
        return status;
    }
    initialized_ = true;

    if (perform_software_reset)
        status = softReset();

    std::array<std::uint8_t, 2> chip_id{};
    if (isOk(status))
        status = readChipId(chip_id);

    std::uint16_t x_resolution{};
    std::uint16_t y_resolution{};
    if (isOk(status))
        status = readResolution(x_resolution, y_resolution);
    if (isOk(status) && (x_resolution == 0U || y_resolution == 0U))
        status = Status::invalid_data;

    std::array<std::uint8_t, 8> firmware{};
    if (isOk(status))
        status = readFirmwareVersion(firmware);

    if (isError(status))
    {
        PDL_LOGE("Jadard initialization failed: %s", statusName(status));
        const Status cleanup_status = device_.deinitialize();
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "Jadard transport cleanup failed: %s",
                statusName(cleanup_status));
        }
        initialized_ = false;
        return status;
    }

    PDL_LOGI(
        "Jadard initialized: ID=%02X%02X, resolution=%ux%u, FW=%02X.%02X.%02X.%02X.%02X.%02X.%02X.%02X",
        chip_id[0],
        chip_id[1],
        x_resolution,
        y_resolution,
        firmware[0],
        firmware[1],
        firmware[2],
        firmware[3],
        firmware[4],
        firmware[5],
        firmware[6],
        firmware[7]);
    return Status::ok;
}

Status JadardTouch::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    const Status status = device_.deinitialize();
    if (isOk(status))
    {
        initialized_ = false;
        PDL_LOGI("Jadard deinitialized");
    }
    return status;
}

bool JadardTouch::isInitialized() const noexcept
{
    return initialized_;
}

Status JadardTouch::softReset(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    Status status = writeRegisterByte(
        kSoftwareResetAddress, 0xA5, timeout_ms);
    if (isError(status))
        return status;
    vTaskDelay(pdMS_TO_TICKS(200));

    status = writeRegisterByte(kPowerOnResetAddress, 0x00, timeout_ms);
    if (isError(status))
        return status;
    vTaskDelay(pdMS_TO_TICKS(10));
    return Status::ok;
}

Status JadardTouch::readChipId(
    std::array<std::uint8_t, 2> &id,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::array<std::uint8_t, 2> value{};
    const Status status = readRegister(
        kChipIdAddress,
        value.data(),
        value.size(),
        timeout_ms,
        true,
        0x02);
    if (isOk(status))
        id = value;
    return status;
}

Status JadardTouch::readFirmwareVersion(
    std::array<std::uint8_t, 8> &version,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::array<std::uint8_t, 8> value{};
    const Status status = readRegister(
        kFirmwareVersionAddress,
        value.data(),
        value.size(),
        timeout_ms,
        false,
        0);
    if (isOk(status))
        version = value;
    return status;
}

Status JadardTouch::readResolution(
    std::uint16_t &x_resolution,
    std::uint16_t &y_resolution,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::array<std::uint8_t, 4> value{};
    const Status status = readRegister(
        kResolutionAddress,
        value.data(),
        value.size(),
        timeout_ms,
        false,
        0);
    if (isOk(status))
    {
        x_resolution = static_cast<std::uint16_t>(value[0]) |
                       static_cast<std::uint16_t>(value[1] << 8U);
        y_resolution = static_cast<std::uint16_t>(value[2]) |
                       static_cast<std::uint16_t>(value[3] << 8U);
    }
    return status;
}

Status JadardTouch::readTouchData(
    JadardTouchData &data,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::array<std::uint8_t, kTouchReportBytes> report{};
    const Status status = readRegister(
        kTouchDataAddress,
        report.data(),
        report.size(),
        timeout_ms,
        true,
        0x04);
    if (isError(status))
        return status;

    JadardTouchData parsed{};
    const std::uint8_t reported_count = report[0];
    if (reported_count > JadardTouchData::maximumPoints)
        return Status::invalid_data;
    if (reported_count == 0U)
    {
        data = parsed;
        return Status::ok;
    }

    for (std::uint8_t index = 0; index < reported_count; ++index)
    {
        const std::size_t offset =
            kTouchHeaderBytes + index * kTouchPointBytes;
        auto &point = parsed.points[index];
        point.x = static_cast<std::uint16_t>(report[offset] << 8U) |
                  report[offset + 1U];
        point.y = static_cast<std::uint16_t>(report[offset + 2U] << 8U) |
                  report[offset + 3U];
        point.strength = report[offset + 4U];
    }

    parsed.finger_count = reported_count;
    const auto &last = parsed.points[reported_count - 1U];
    if (last.x == 0xFFFFU && last.y == 0xFFFFU && last.strength == 0U)
    {
        parsed.edge_touch = true;
        --parsed.finger_count;
        parsed.points[parsed.finger_count] = {};
    }

    data = parsed;
    return Status::ok;
}

Status JadardTouch::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status JadardTouch::readRegister(
    std::uint32_t address,
    std::uint8_t *data,
    std::size_t size,
    std::uint32_t timeout_ms,
    bool include_window,
    std::uint8_t window) const
{
    if (data == nullptr || size == 0U)
        return Status::invalid_argument;

    std::array<std::uint8_t, 6> command{};
    encodeAddress(address, command.data());
    std::size_t command_size = 4;
    if (include_window)
    {
        command[4] = 0x00;
        command[5] = window;
        command_size = command.size();
    }

    return device_.writeRead(
        command.data(),
        command_size,
        data,
        size,
        timeout_ms);
}

Status JadardTouch::writeRegisterByte(
    std::uint32_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    std::array<std::uint8_t, 5> command{};
    encodeAddress(address, command.data());
    command[4] = value;
    return device_.write(command.data(), command.size(), timeout_ms);
}
}
