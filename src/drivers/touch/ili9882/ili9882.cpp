#include <pdl/drivers/touch/ili9882/ili9882.hpp>

#include <algorithm>
#include <array>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <pdl/core/log.hpp>

namespace
{
constexpr std::uint8_t kReadDataControl = 0xF6;
constexpr std::uint8_t kSleepCommand = 0x01;
constexpr std::uint8_t kSenseFunction = 0x01;
constexpr std::uint8_t kSleepFunction = 0x02;
constexpr std::uint8_t kSleepIn = 0x00;
constexpr std::uint8_t kSleepOut = 0x01;
constexpr std::uint8_t kDeepSleepIn = 0x03;
constexpr std::uint8_t kGetTouchInfo = 0x20;
constexpr std::uint8_t kGetFirmwareVersion = 0x21;
constexpr std::uint8_t kGetProtocolVersion = 0x22;
constexpr std::uint8_t kGetCoreVersionLegacy = 0x23;
constexpr std::uint8_t kGetCoreVersion = 0x24;
constexpr std::uint8_t kGetPanelInfo = 0x29;
constexpr std::uint8_t kGetReportFormat = 0x37;
constexpr std::uint8_t kPacketDemo = 0x5A;
constexpr std::uint8_t kPacketDemoHighResolution = 0x5B;
constexpr std::uint8_t kIceOpen = 0x25;
constexpr std::uint8_t kIceClose = 0x1B;
constexpr std::uint32_t kIcePidAddress = 0x04009C;
constexpr std::uint32_t kIceFlashCsAddress = 0x041000;
constexpr std::uint32_t kIceFlashDualAddress = 0x041003;
constexpr std::uint32_t kIceResetAddress = 0x040050;
constexpr std::uint8_t kHighResolution = 1;
constexpr std::size_t kLowPacketSize = 43;
constexpr std::size_t kHighPacketSize = 72;
constexpr std::uint32_t kCommandDelayMs = 5;
constexpr std::uint32_t kCoreVersion1430 = 0x01040300;
constexpr std::uint32_t kCoreVersion1470 = 0x01040700;

void delayMs(std::uint32_t ms)
{
    // Include the partial current tick; 1/5 ms must not become a zero delay
    // when FreeRTOS runs at 100 Hz.
    vTaskDelay(pdMS_TO_TICKS(ms) + 1);
}

std::uint16_t scaleCoordinate(std::uint16_t value, std::uint16_t input_max,
                              std::uint16_t output_max, bool already_pixels) noexcept
{
    if (output_max == 0U)
        return 0;
    std::uint32_t result = value;
    if (!already_pixels && input_max != 0U)
        result = static_cast<std::uint32_t>((static_cast<std::uint64_t>(value) * output_max) /
                                            input_max);
    return static_cast<std::uint16_t>(std::min<std::uint32_t>(result, output_max - 1U));
}

std::uint8_t checksum(const std::uint8_t *data, std::size_t size) noexcept
{
    std::uint8_t result = 0;
    for (std::size_t index = 0; index < size; ++index)
        result = static_cast<std::uint8_t>(result - data[index]);
    return result;
}
}

namespace pdl::touch
{
Ili9882Touch::Ili9882Touch(I2cDevice &device) noexcept
    : device_(device)
{
}

Status Ili9882Touch::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status Ili9882Touch::commandRead(std::uint8_t command, std::uint8_t *response,
                                 std::size_t response_size,
                                 std::uint32_t timeout_ms, bool send_preamble) const
{
    if (response == nullptr || response_size == 0U)
        return Status::invalid_argument;
    const std::uint8_t preamble[] = {kReadDataControl, command};
    Status status = Status::io_error;
    for (int retry = 0; retry < 3; ++retry)
    {
        if (send_preamble)
        {
            status = device_.write(preamble, sizeof(preamble), timeout_ms);
            if (isError(status))
                continue;
        }
        status = device_.write(&command, 1, timeout_ms);
        if (isError(status))
            continue;
        delayMs(kCommandDelayMs);
        status = device_.read(response, response_size, timeout_ms);
        if (isOk(status) && response[0] == command)
            return Status::ok;
        if (isOk(status))
            status = Status::invalid_data;
    }
    return status;
}

Status Ili9882Touch::sendSleepCommand(std::uint8_t value,
                                      std::uint32_t timeout_ms) const
{
    const std::uint8_t command[] = {kSleepCommand, kSleepFunction, value};
    const Status status = device_.write(command, sizeof(command), timeout_ms);
    if (isOk(status))
        delayMs(kCommandDelayMs);
    return status;
}

Status Ili9882Touch::initialize(bool perform_software_reset, std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (status != Status::already_initialized && isError(status))
        return status;
    initialized_ = true;
    state_ = Ili9882State::working;
    chip_id_ = {};
    firmware_version_ = {};
    core_version_ = 0;
    raw_x_max_ = raw_y_max_ = 2048;
    x_resolution_ = 720;
    y_resolution_ = 1440;
    coordinates_are_pixels_ = false;
    report_resolution_ = 0;
    packet_length_ = kLowPacketSize;

    std::array<std::uint8_t, 2> detected_id{};
    status = readChipId(detected_id, timeout_ms);
    if (isOk(status))
        chip_id_ = detected_id;
    else
        PDL_LOGW("ILI9882 ICE chip-ID query failed: %s; checking firmware protocol",
                 statusName(status));

    if (perform_software_reset)
    {
        status = softReset(timeout_ms);
        if (isError(status))
            goto fail;
    }

    {
        std::array<std::uint8_t, 4> response{};
        status = commandRead(kGetProtocolVersion, response.data(), response.size(), timeout_ms);
        if (isError(status))
        {
            PDL_LOGE("ILI9882 protocol version query failed: %s", statusName(status));
            goto fail;
        }
    }
    {
        std::array<std::uint8_t, 5> response{};
        status = commandRead(kGetCoreVersion, response.data(), response.size(), timeout_ms);
        if (isError(status))
        {
            status = commandRead(kGetCoreVersionLegacy, response.data(), 4, timeout_ms);
            response[4] = 0;
        }
        if (isOk(status))
            core_version_ = (static_cast<std::uint32_t>(response[1]) << 24U) |
                            (static_cast<std::uint32_t>(response[2]) << 16U) |
                            (static_cast<std::uint32_t>(response[3]) << 8U) |
                            response[4];
    }
    status = readFirmwareVersion(firmware_version_, timeout_ms);
    if (isError(status))
    {
        PDL_LOGE("ILI9882 firmware version query failed: %s", statusName(status));
        goto fail;
    }
    {
        std::array<std::uint8_t, 14> response{};
        status = commandRead(kGetTouchInfo, response.data(), response.size(), timeout_ms);
        if (isOk(status))
        {
            raw_x_max_ = static_cast<std::uint16_t>(response[3] | (response[4] << 8U));
            raw_y_max_ = static_cast<std::uint16_t>(response[5] | (response[6] << 8U));
        }
    }
    status = readResolution(x_resolution_, y_resolution_, timeout_ms);
    if (isError(status))
        PDL_LOGW("ILI9882 panel resolution query failed; using %ux%u",
                 x_resolution_, y_resolution_);
    if (core_version_ >= kCoreVersion1470)
    {
        std::array<std::uint8_t, 2> response{};
        if (isOk(commandRead(kGetReportFormat, response.data(), response.size(), timeout_ms, false)))
        {
            report_resolution_ = response[1] & 0x07U;
            packet_length_ = report_resolution_ == kHighResolution
                                 ? static_cast<std::uint8_t>(kHighPacketSize)
                                 : static_cast<std::uint8_t>(kLowPacketSize);
        }
    }
    PDL_LOGI("ILI9882 touch ready: %ux%u, %u-byte reports", x_resolution_, y_resolution_, packet_length_);
    return Status::ok;

fail:
    initialized_ = false;
    (void)device_.deinitialize();
    return status;
}

Status Ili9882Touch::deinitialize() noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    initialized_ = false;
    state_ = Ili9882State::sleeping;
    return device_.deinitialize();
}

bool Ili9882Touch::isInitialized() const noexcept
{
    return initialized_;
}

Status Ili9882Touch::setState(Ili9882State state, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (state == state_)
        return Status::ok;

    Status status = Status::ok;
    switch (state)
    {
    case Ili9882State::working:
        status = sendSleepCommand(kSleepOut, timeout_ms);
        if (isOk(status))
        {
            const std::uint8_t sense[] = {kSleepCommand, kSenseFunction, 0x01};
            status = device_.write(sense, sizeof(sense), timeout_ms);
        }
        break;
    case Ili9882State::sleeping:
        {
            const std::uint8_t sense[] = {kSleepCommand, kSenseFunction, 0x00};
            status = device_.write(sense, sizeof(sense), timeout_ms);
        }
        if (isOk(status))
            status = sendSleepCommand(kSleepIn, timeout_ms);
        break;
    case Ili9882State::low_power:
        {
            const std::uint8_t sense[] = {kSleepCommand, kSenseFunction, 0x00};
            status = device_.write(sense, sizeof(sense), timeout_ms);
        }
        if (isOk(status))
            status = sendSleepCommand(kDeepSleepIn, timeout_ms);
        break;
    default:
        return Status::invalid_argument;
    }
    if (isOk(status))
        state_ = state;
    return status;
}

Ili9882State Ili9882Touch::state() const noexcept
{
    return state_;
}

Status Ili9882Touch::softReset(std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    // The vendor whole-reset path enters ICE mode and writes the TDDI reset
    // keys (without touching flash), matching ili_ic_whole_reset(false, false).
    const std::array<std::uint8_t, 4> open = {kIceOpen, 0x62, 0x10, 0x18};
    const std::array<std::uint8_t, 8> pre_key = {
        kIceOpen,
        static_cast<std::uint8_t>(kIceResetAddress),
        static_cast<std::uint8_t>(kIceResetAddress >> 8U),
        static_cast<std::uint8_t>(kIceResetAddress >> 16U),
        0x78, 0x98, 0x00, 0xA0};
    const std::array<std::uint8_t, 8> reset_key = {
        kIceOpen,
        static_cast<std::uint8_t>(kIceResetAddress),
        static_cast<std::uint8_t>(kIceResetAddress >> 8U),
        static_cast<std::uint8_t>(kIceResetAddress >> 16U),
        0x78, 0x98, 0x01, 0xA0};
    const std::array<std::uint8_t, 4> close = {kIceClose, 0x62, 0x10, 0x18};
    Status status = device_.write(open.data(), open.size(), timeout_ms);
    if (isOk(status))
        status = device_.write(pre_key.data(), pre_key.size(), timeout_ms);
    if (isOk(status))
        status = device_.write(reset_key.data(), reset_key.size(), timeout_ms);
    const Status close_status = device_.write(close.data(), close.size(), timeout_ms);
    if (isError(status))
        return status;
    if (isError(close_status))
        return close_status;
    delayMs(65);
    return Status::ok;
}

Status Ili9882Touch::readChipId(std::array<std::uint8_t, 2> &id,
                                std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    const std::array<std::uint8_t, 4> open = {kIceOpen, 0x62, 0x10, 0x18};
    const std::array<std::uint8_t, 4> close = {kIceClose, 0x62, 0x10, 0x18};
    const std::array<std::uint8_t, 5> flash_cs = {
        kIceOpen,
        static_cast<std::uint8_t>(kIceFlashCsAddress),
        static_cast<std::uint8_t>(kIceFlashCsAddress >> 8U),
        static_cast<std::uint8_t>(kIceFlashCsAddress >> 16U), 0x01};
    const std::array<std::uint8_t, 5> flash_dual = {
        kIceOpen,
        static_cast<std::uint8_t>(kIceFlashDualAddress),
        static_cast<std::uint8_t>(kIceFlashDualAddress >> 8U),
        static_cast<std::uint8_t>(kIceFlashDualAddress >> 16U), 0x00};
    const std::array<std::uint8_t, 4> pid_address = {
        kIceOpen,
        static_cast<std::uint8_t>(kIcePidAddress),
        static_cast<std::uint8_t>(kIcePidAddress >> 8U),
        static_cast<std::uint8_t>(kIcePidAddress >> 16U)};
    Status status = device_.write(open.data(), open.size(), timeout_ms);
    if (isError(status))
        return status; // ICE was never opened; do not send a second rejected command.
    delayMs(1);
    std::array<std::uint8_t, 4> pid{};
    if (isOk(status))
        status = device_.write(flash_cs.data(), flash_cs.size(), timeout_ms);
    if (isOk(status))
        status = device_.write(flash_dual.data(), flash_dual.size(), timeout_ms);
    if (isOk(status))
        status = device_.write(pid_address.data(), pid_address.size(), timeout_ms);
    if (isOk(status))
        status = device_.read(pid.data(), pid.size(), timeout_ms);
    const Status close_status = device_.write(close.data(), close.size(), timeout_ms);
    delayMs(65);
    if (isError(status))
        return status;
    if (isError(close_status))
        return close_status;
    const std::uint32_t value = static_cast<std::uint32_t>(pid[0]) |
                                (static_cast<std::uint32_t>(pid[1]) << 8U) |
                                (static_cast<std::uint32_t>(pid[2]) << 16U) |
                                (static_cast<std::uint32_t>(pid[3]) << 24U);
    const std::uint16_t chip_id = static_cast<std::uint16_t>(value >> 16U);
    if (chip_id != expectedChipId)
        return Status::device_not_found;
    id[0] = static_cast<std::uint8_t>(chip_id >> 8U);
    id[1] = static_cast<std::uint8_t>(chip_id);
    return Status::ok;
}

Status Ili9882Touch::readFirmwareVersion(std::array<std::uint8_t, 8> &version,
                                         std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::array<std::uint8_t, 9> response{};
    const Status status = commandRead(kGetFirmwareVersion, response.data(), response.size(),
                                      timeout_ms);
    if (isOk(status))
        std::copy(response.begin() + 1, response.end(), version.begin());
    return status;
}

Status Ili9882Touch::readResolution(std::uint16_t &x_resolution,
                                    std::uint16_t &y_resolution,
                                    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    std::array<std::uint8_t, 6> response{};
    const bool pixel_flag_available = core_version_ >= kCoreVersion1430;
    const Status status = commandRead(kGetPanelInfo, response.data(), pixel_flag_available ? 6 : 5,
                                      timeout_ms, false);
    if (isOk(status))
    {
        const auto width = static_cast<std::uint16_t>((response[1] << 8U) | response[2]);
        const auto height = static_cast<std::uint16_t>((response[3] << 8U) | response[4]);
        if (width != 0 && height != 0)
        {
            x_resolution = width;
            y_resolution = height;
        }
        coordinates_are_pixels_ = pixel_flag_available && response[5] != 0U;
    }
    return status;
}

Status Ili9882Touch::readTouchData(Ili9882TouchData &data,
                                   std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    data = {};
    std::array<std::uint8_t, kHighPacketSize> packet{};
    const std::size_t packet_size = packet_length_ == kHighPacketSize ? kHighPacketSize : kLowPacketSize;
    Status status = device_.read(packet.data(), packet_size, timeout_ms);
    if (isError(status))
        return status;
    if (checksum(packet.data(), packet_size - 1U) != packet[packet_size - 1U])
        return Status::invalid_data;
    const bool high = report_resolution_ == kHighResolution;
    if (packet[0] != (high ? kPacketDemoHighResolution : kPacketDemo))
        return Status::invalid_data;
    const std::size_t point_offset = high ? 4U : 1U;
    const std::size_t point_size = high ? 5U : 4U;
    for (std::size_t slot = 0;
         slot < 10U && data.finger_count < Ili9882TouchData::maximumPoints;
         ++slot)
    {
        const std::size_t offset = point_offset + slot * point_size;
        if (high)
        {
            if (packet[offset] == 0xFF && packet[offset + 1] == 0xFF &&
                packet[offset + 2] == 0xFF && packet[offset + 3] == 0xFF)
                continue;
            data.points[data.finger_count++] = {
                scaleCoordinate(static_cast<std::uint16_t>((packet[offset] << 8U) | packet[offset + 1]),
                                raw_x_max_, x_resolution_, coordinates_are_pixels_),
                scaleCoordinate(static_cast<std::uint16_t>((packet[offset + 2] << 8U) | packet[offset + 3]),
                                raw_y_max_, y_resolution_, coordinates_are_pixels_),
                static_cast<std::uint8_t>(
                    packet[offset + 4] == 0U ? 1U : packet[offset + 4])};
        }
        else
        {
            if (packet[offset] == 0xFF && packet[offset + 1] == 0xFF && packet[offset + 2] == 0xFF)
                continue;
            data.points[data.finger_count++] = {
                scaleCoordinate(static_cast<std::uint16_t>(((packet[offset] & 0xF0U) << 4U) |
                                                            packet[offset + 1]),
                                2048, x_resolution_, coordinates_are_pixels_),
                scaleCoordinate(static_cast<std::uint16_t>(((packet[offset] & 0x0FU) << 8U) |
                                                            packet[offset + 2]),
                                2048, y_resolution_, coordinates_are_pixels_),
                static_cast<std::uint8_t>(
                    packet[offset + 3] == 0U ? 1U : packet[offset + 3])};
        }
    }
    return Status::ok;
}
}
