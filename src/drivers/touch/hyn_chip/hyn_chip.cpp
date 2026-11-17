// Ported from the supplied Hynitron V2.10 20241111 hyn_driver_for_esp32.
// Normal runtime protocols only; panel firmware blobs remain outside PDL.
#include <pdl/drivers/touch/hyn_chip/hyn_chip.hpp>

#include <pdl/core/log.hpp>

#include "hyn_chip_registers.hpp"

namespace
{
using pdl::touch::HynChipSeries;
using pdl::touch::HynTouchPoint;

bool isWide(HynChipSeries series) noexcept
{
    return series == HynChipSeries::cst66xx || series == HynChipSeries::cst36xxes;
}

bool isSmall(HynChipSeries series) noexcept
{
    return series == HynChipSeries::cst7xx || series == HynChipSeries::cst8xxT;
}

std::uint16_t le16(const std::uint8_t *p) noexcept
{
    return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8U));
}

std::uint32_t le32(const std::uint8_t *p) noexcept
{
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) | (static_cast<std::uint32_t>(p[3]) << 24U);
}

std::uint32_t be32(const std::uint8_t *p) noexcept
{
    return (static_cast<std::uint32_t>(p[0]) << 24U) | (static_cast<std::uint32_t>(p[1]) << 16U) |
           (static_cast<std::uint32_t>(p[2]) << 8U) | static_cast<std::uint32_t>(p[3]);
}

void encode(std::uint32_t value, std::uint8_t *bytes, std::size_t size) noexcept
{
    for (std::size_t i = size; i > 0; --i)
    {
        bytes[i - 1] = static_cast<std::uint8_t>(value);
        value >>= 8U;
    }
}

HynTouchPoint compactPoint(const std::uint8_t *p) noexcept
{
    HynTouchPoint point{};
    point.track_id = p[0] >> 4U;
    point.pressed = (p[0] & 0x0FU) == 0x06;
    point.x = static_cast<std::uint16_t>((p[1] << 4U) | (p[3] >> 4U));
    point.y = static_cast<std::uint16_t>((p[2] << 4U) | (p[3] & 0x0FU));
    point.strength = p[4];
    return point;
}
}

namespace pdl::touch
{
namespace reg = hyn_chip_registers;

HynChip::HynChip(I2cDevice &device, Delay &delay) noexcept : device_(device), delay_(delay) {}

Status HynChip::initialize(const HynChipConfig &config, std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (transport_initialized_)
        return Status::busy; // A previous cleanup failed; deinitialize() can retry.
    if (timeout_ms == 0 || defaultI2cAddress(config.series) == 0 ||
        ((isSmall(config.series) || config.series == HynChipSeries::cst3xx) &&
         config.expected_chip_type == 0) ||
        (isSmall(config.series) && config.expected_chip_type > 0xFF) ||
        (!isSmall(config.series) && !isWide(config.series) && config.expected_chip_type > 0xFFFF))
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
        return status;
    transport_initialized_ = true;
    config_ = config;
    mode_ = HynWorkMode::normal;
    proximity_enabled_ = false;

    HynChipInfo info{};
    status = fetchChipInfo(info, timeout_ms);
    if (isOk(status) && config.expected_chip_type != 0 && info.chip_type != config.expected_chip_type)
        status = Status::device_not_found;
    if (isError(status))
    {
        const Status cleanup = device_.deinitialize();
        if (isOk(cleanup))
            transport_initialized_ = false;
        else
            PDL_LOGE("HYN initialization cleanup failed: %s", statusName(cleanup));
        PDL_LOGE("HYN initialization failed: %s", statusName(status));
        return status;
    }
    info_ = info;
    initialized_ = true;
    PDL_LOGI("HYN initialized: series=%u type=0x%08lX FW=0x%08lX",
             static_cast<unsigned int>(config.series), static_cast<unsigned long>(info.chip_type),
             static_cast<unsigned long>(info.firmware_version));
    return Status::ok;
}

Status HynChip::deinitialize()
{
    if (!transport_initialized_)
        return Status::not_initialized;
    const Status status = device_.deinitialize();
    if (isOk(status))
    {
        initialized_ = false;
        transport_initialized_ = false;
        proximity_enabled_ = false;
        info_ = {};
        mode_ = HynWorkMode::normal;
        PDL_LOGI("HYN deinitialized");
    }
    return status;
}

Status HynChip::readChipInfo(HynChipInfo &info) const
{
    if (!initialized_)
        return Status::not_initialized;
    info = info_; // Initialization snapshot; avoids changing modes during input.
    return Status::ok;
}

Status HynChip::fetchChipInfo(HynChipInfo &info, std::uint32_t timeout_ms) const
{
    const auto series = config_.series;
    std::array<std::uint8_t, 50> bytes{};
    Status status{};
    if (isSmall(series))
    {
        const bool seven = series == HynChipSeries::cst7xx;
        status = readRegister(seven ? reg::info7xx : reg::info8xxT, 1, bytes.data(), seven ? 6 : 4, timeout_ms);
        if (isError(status))
            return status;
        info.chip_type = bytes[seven ? 4 : 0];
        info.project_id = bytes[seven ? 3 : 1];
        info.firmware_version = bytes[seven ? 0 : 2];
        return applyMode(HynWorkMode::normal, timeout_ms);
    }
    if (isWide(series))
    {
        status = applyMode(HynWorkMode::normal, timeout_ms);
        if (isError(status))
            return status;
        status = readRegister(series == HynChipSeries::cst66xx ? reg::info66xx : reg::info36xxes,
                              4, bytes.data(), bytes.size(), timeout_ms);
        if (isError(status))
            return status;
        // Firmware's CACA signature is the only runtime identity check in the reference.
        if (bytes[2] != 0xCA || bytes[3] != 0xCA)
            return Status::device_not_found;
        info.chip_type = le32(bytes.data());
        info.project_id = le32(bytes.data() + 36);
        info.firmware_version = le32(bytes.data() + 32);
        info.x_resolution = le16(bytes.data() + 28);
        info.y_resolution = le16(bytes.data() + 30);
        info.sensor_tx_count = bytes[48];
        info.sensor_rx_count = bytes[49];
        info.key_count = bytes[27];
        // Reference initialization returns to normal mode once more after info.
        return applyMode(HynWorkMode::normal, timeout_ms);
    }

    if (series == HynChipSeries::cst92xx)
    {
        status = unlock92xx(timeout_ms);
        if (isError(status))
            return status;
    }
    status = command(reg::enterInfo, 2, timeout_ms);
    Status read_status = status;
    if (isOk(status))
    {
        // CST3240 has no delay here in the reference.
        if (series != HynChipSeries::cst3240)
            delay_.delayMilliseconds(series == HynChipSeries::cst92xx ? 5 : 1);
        if (series == HynChipSeries::cst3240)
        {
            read_status = readRegister(reg::info3240, 2, bytes.data(), 8, timeout_ms);
            if (isOk(read_status))
                read_status = readRegister(reg::info, 2, bytes.data() + 8, 8, timeout_ms);
        }
        else
            read_status = readRegister(reg::info, 2, bytes.data(), 28, timeout_ms);
    }
    // Restore the operational mode even when the info transfer failed.
    const Status restore = applyMode(HynWorkMode::normal, timeout_ms);
    if (isError(read_status))
        return read_status;
    if (isError(restore))
        return restore;

    const bool c3240 = series == HynChipSeries::cst3240;
    const auto *geometry = bytes.data() + (c3240 ? 8 : 0);
    info.sensor_tx_count = series == HynChipSeries::cst92xx ? le16(geometry) : geometry[0];
    info.sensor_rx_count = geometry[2];
    info.key_count = geometry[3];
    info.x_resolution = le16(geometry + 4);
    info.y_resolution = le16(geometry + 6);
    info.project_id = le16(bytes.data() + (c3240 ? 0 : 16));
    info.chip_type = le16(bytes.data() + (c3240 ? 2 : 18));
    info.firmware_version = le32(bytes.data() + (c3240 ? 4 : 20));
    if (series == HynChipSeries::cst92xx)
        info.firmware_checksum = le32(bytes.data() + 24);
    if ((c3240 && info.chip_type != 0x3240) ||
        (series == HynChipSeries::cst226se && info.chip_type != 0x00A8) ||
        (series == HynChipSeries::cst92xx && info.chip_type != 0x9217 && info.chip_type != 0x9220))
        return Status::device_not_found;
    return Status::ok;
}

Status HynChip::unlock92xx(std::uint32_t timeout_ms) const
{
    Status status = Status::invalid_data;
    for (unsigned int attempt = 0; attempt < 3; ++attempt)
    {
        status = command(reg::unlock92xx, 2, timeout_ms);
        if (isOk(status))
        {
            delay_.delayMilliseconds(1);
            std::uint8_t bytes[2]{};
            status = readRegister(reg::unlockStatus92xx, 2, bytes, sizeof(bytes), timeout_ms);
            if (isOk(status) && bytes[1] == 0x1E)
                return Status::ok;
            if (isOk(status))
                status = Status::invalid_data;
        }
        delay_.delayMilliseconds(1);
    }
    return status;
}

Status HynChip::applyMode(HynWorkMode mode, std::uint32_t timeout_ms) const
{
    const auto series = config_.series;
    if (isWide(series))
    {
        Status status = command(reg::wideUnlock, 4, timeout_ms);
        if (isError(status))
            return status;
        delay_.delayMilliseconds(1);
        status = command(reg::wideUnlock, 4, timeout_ms);
        if (isError(status))
            return status;
        switch (mode)
        {
        case HynWorkMode::normal:
            status = command(reg::wideNormal, 4, timeout_ms);
            if (isOk(status))
                status = command(reg::wideGestureDisable, 4, timeout_ms);
            if (isOk(status))
                status = command(reg::wideStart, 4, timeout_ms);
            return status;
        case HynWorkMode::gesture: return command(reg::wideGesture, 4, timeout_ms);
        case HynWorkMode::low_power: return command(reg::wideLowPower, 4, timeout_ms);
        case HynWorkMode::deep_sleep: return command(reg::wideSleep, 4, timeout_ms);
        }
    }
    if (series == HynChipSeries::cst7xx)
    {
        switch (mode)
        {
        case HynWorkMode::normal: return command(reg::normal7xx, 2, timeout_ms);
        case HynWorkMode::gesture: return command(reg::gestureEnable7xx, 2, timeout_ms);
        case HynWorkMode::deep_sleep: return command(reg::sleep7xx, 2, timeout_ms);
        default: return Status::unsupported;
        }
    }
    if (series == HynChipSeries::cst8xxT)
    {
        const Status probe = command(reg::reportSmall, 1, timeout_ms);
        if (isError(probe))
            return probe; // Reference resets GPIO on failure; BSP must recover.
        switch (mode)
        {
        case HynWorkMode::normal: return Status::ok; // Hardware reset already done by BSP.
        case HynWorkMode::gesture: return command(reg::gestureEnable8xxT, 2, timeout_ms);
        case HynWorkMode::deep_sleep: return command(reg::sleep8xxT, 2, timeout_ms);
        default: return Status::unsupported;
        }
    }
    if (series == HynChipSeries::cst92xx)
    {
        const Status unlock = unlock92xx(timeout_ms);
        if (isError(unlock))
            return unlock;
    }
    switch (mode)
    {
    case HynWorkMode::normal:
        if (series == HynChipSeries::cst226se)
        {
            const Status reset = command(reg::softReset226se, 2, timeout_ms);
            if (isError(reset))
                return reset;
        }
        return command(reg::normal, 2, timeout_ms);
    case HynWorkMode::gesture:
        return series == HynChipSeries::cst3xx || series == HynChipSeries::cst226se
                   ? command(reg::gestureEnable, 3, timeout_ms) : command(reg::gesture, 2, timeout_ms);
    case HynWorkMode::low_power:
        return series == HynChipSeries::cst92xx ? command(reg::lowPower92xx, 2, timeout_ms) : Status::unsupported;
    case HynWorkMode::deep_sleep: return command(reg::deepSleep, 2, timeout_ms);
    }
    return Status::invalid_argument;
}

Status HynChip::setWorkMode(HynWorkMode mode, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (mode != HynWorkMode::normal && mode != HynWorkMode::gesture &&
        mode != HynWorkMode::low_power && mode != HynWorkMode::deep_sleep)
        return Status::invalid_argument;
    if (mode == HynWorkMode::low_power && !isWide(config_.series) && config_.series != HynChipSeries::cst92xx)
        return Status::unsupported;
    if (mode == mode_)
        return Status::ok;
    if (mode_ == HynWorkMode::deep_sleep ||
        (config_.series == HynChipSeries::cst8xxT && mode_ == HynWorkMode::gesture && mode != HynWorkMode::deep_sleep))
        return Status::unsupported;
    const Status status = applyMode(mode, timeout_ms);
    if (isOk(status))
    {
        mode_ = mode;
        PDL_LOGI("HYN mode=%u", static_cast<unsigned int>(mode));
    }
    else
    {
        initialized_ = false; // Hardware mode may have changed partially.
        PDL_LOGE("HYN mode change failed; reset/reinitialize required: %s", statusName(status));
    }
    return status;
}

Status HynChip::readTouchData(HynTouchData &data, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (mode_ == HynWorkMode::deep_sleep)
        return Status::busy;
    HynTouchData parsed{};
    Status status{};
    if (isWide(config_.series))
        status = readWideReport(parsed, timeout_ms);
    else if (isSmall(config_.series))
        status = readSmallReport(parsed, timeout_ms);
    else if (config_.series == HynChipSeries::cst92xx)
        status = read92xxReport(parsed, timeout_ms);
    else if (mode_ == HynWorkMode::gesture)
    {
        status = readRegister(reg::gestureData, 2, &parsed.gesture_code, 1, timeout_ms);
        parsed.gesture_code &= 0x7F;
        parsed.has_gesture = true;
        if (isOk(status) && parsed.gesture_code > 32)
            status = Status::invalid_data;
    }
    else
        status = readCompactReport(parsed, timeout_ms);
    if (isOk(status))
        data = parsed;
    return status;
}

Status HynChip::readCompactReport(HynTouchData &data, std::uint32_t timeout_ms) const
{
    std::array<std::uint8_t, HynTouchData::maximumPoints * reg::pointBytes + 3> bytes{};
    Status status = readRegister(reg::report, 2, bytes.data(), 7, timeout_ms);
    if (isError(status))
        return status;
    if (bytes[6] != reg::marker)
        return acknowledge(Status::invalid_data, false, timeout_ms);
    if (bytes[0] == reg::marker)
        return acknowledge(Status::busy, false, timeout_ms);
    const std::uint8_t count = bytes[5] & 0x7F;
    const bool key = (bytes[5] & 0x80) != 0;
    if (count > HynTouchData::maximumPoints)
        return acknowledge(Status::invalid_data, false, timeout_ms);
    std::size_t extra = count > 1 ? (count - 1) * reg::pointBytes : 0;
    if (key && count > 0)
        extra += 3;
    else if (!key && count > 1 && config_.series == HynChipSeries::cst3xx)
        ++extra; // CST3xx includes a trailing byte in its continuation read.
    if (extra > 0)
        status = readRegister(reg::reportContinuation, 2, bytes.data() + 5, extra, timeout_ms);
    status = acknowledge(status, false, timeout_ms);
    if (isError(status))
        return status;
    if (key)
    {
        const auto *k = bytes.data() + count * reg::pointBytes;
        data.key_count = 1;
        data.keys[0] = {static_cast<std::uint8_t>(k[1] >> 4U), (k[0] & 0x0F) == 0x03};
    }
    data.has_touch = !key || count > 0;
    data.point_count = count;
    for (std::size_t i = 0; i < count; ++i)
    {
        data.points[i] = compactPoint(bytes.data() + i * reg::pointBytes);
        if (data.points[i].pressed)
            ++data.finger_count;
    }
    return Status::ok;
}

Status HynChip::readWideReport(HynTouchData &data, std::uint32_t timeout_ms) const
{
    const bool es = config_.series == HynChipSeries::cst36xxes;
    const std::size_t header = es ? 6 : 4;
    std::array<std::uint8_t, 6 + HynTouchData::maximumPoints * reg::pointBytes> bytes{};
    Status status = readRegister(es ? reg::report36xxes : reg::report66xx, 4,
                                 bytes.data(), header + reg::pointBytes, timeout_ms);
    if (isError(status))
        return status;
    const std::uint8_t type = bytes[header - 2];
    const std::uint8_t count = bytes[header - 1] & 0x0F;
    const std::uint8_t keys = bytes[header - 1] >> 4U;
    const std::size_t total = count + keys;
    if (total > HynTouchData::maximumPoints)
        return acknowledge(Status::invalid_data, true, timeout_ms);
    if (total > 1)
        status = device_.read(bytes.data() + header + reg::pointBytes, (total - 1) * reg::pointBytes, timeout_ms);
    if (isOk(status) && !es)
    {
        std::uint16_t sum = 0x55;
        for (std::size_t i = 0; i < total * reg::pointBytes; ++i)
            sum = static_cast<std::uint16_t>(sum + bytes[header + i]);
        if (sum != le16(bytes.data()))
            status = Status::invalid_data;
    }
    status = acknowledge(status, true, timeout_ms);
    if (isError(status))
        return status;
    const auto *payload = bytes.data() + header;
    if (type == 0xF0)
    {
        data.has_gesture = true;
        data.gesture_code = payload[4];
        return Status::ok;
    }
    if (type == 0xE0)
    {
        if (!proximity_enabled_)
            return Status::busy;
        data.has_proximity = true;
        data.proximity_near = payload[0] == 0;
        return Status::ok;
    }
    if (type != 0xFF)
        return Status::invalid_data;
    data.key_count = keys;
    for (std::size_t i = 0; i < keys; ++i)
    {
        const auto value = payload[i * reg::pointBytes + 4];
        data.keys[i] = {static_cast<std::uint8_t>(value & 0x0F), (value >> 4U) != 0};
    }
    data.has_touch = keys == 0 || count > 0;
    data.point_count = count;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto *p = payload + (keys + i) * reg::pointBytes;
        auto &point = data.points[i];
        point.track_id = p[4] & 0x0F;
        point.pressed = (p[4] >> 4U) != 0;
        point.x = static_cast<std::uint16_t>(p[0] | ((p[3] & 0x0F) << 8U));
        point.y = static_cast<std::uint16_t>(p[1] | ((p[3] & 0xF0) << 4U));
        point.strength = p[2];
        if (point.pressed)
            ++data.finger_count;
    }
    return Status::ok;
}

Status HynChip::readSmallReport(HynTouchData &data, std::uint32_t timeout_ms) const
{
    const bool seven = config_.series == HynChipSeries::cst7xx;
    std::array<std::uint8_t, 15> bytes{};
    if (mode_ == HynWorkMode::gesture)
    {
        const Status status = readRegister(seven ? reg::gesture7xx : reg::reportSmall, 1,
                                           bytes.data(), seven ? 1 : 2, timeout_ms);
        if (isError(status))
            return status;
        data.gesture_code = bytes[seven ? 0 : 1];
        data.has_gesture = true;
        return Status::ok;
    }
    const Status status = readRegister(reg::reportSmall, 1, bytes.data(), bytes.size(), timeout_ms);
    if (isError(status))
        return status;
    if (bytes[2] > 2)
        return Status::invalid_data;
    if (seven && proximity_enabled_)
    {
        if (bytes[1] != 0 && bytes[1] != 0xE0 && bytes[1] != 0xC0)
            return Status::invalid_data;
        data.has_proximity = true;
        data.proximity_near = bytes[1] == 0xC0;
    }
    data.has_touch = true;
    // Both controllers always return two slots, including release records.
    // A zero-count frame is authoritative, even if old slot bytes remain.
    if (bytes[2] == 0)
        return Status::ok;
    for (std::size_t i = 0; i < 2; ++i)
    {
        const auto *p = bytes.data() + 3 + i * 6;
        const auto id = p[2] >> 4U;
        const auto event = p[0] & 0xC0;
        if (id > 1 || event == 0xC0)
            continue;
        if (data.point_count > 0 && data.points[0].track_id == id)
            return Status::invalid_data;
        auto &point = data.points[data.point_count++];
        point.track_id = id;
        point.pressed = event != 0x40;
        point.x = static_cast<std::uint16_t>(((p[0] & 0x0F) << 8U) | p[1]);
        point.y = static_cast<std::uint16_t>(((p[2] & 0x0F) << 8U) | p[3]);
        if (point.pressed)
            ++data.finger_count;
    }
    return data.finger_count == bytes[2] ? Status::ok : Status::invalid_data;
}

Status HynChip::read92xxReport(HynTouchData &data, std::uint32_t timeout_ms) const
{
    std::array<std::uint8_t, HynTouchData::maximumPoints * reg::pointBytes + 5> bytes{};
    Status status = readRegister(reg::report, 2, bytes.data(), bytes.size(), timeout_ms);
    if (isError(status))
        return status;
    status = acknowledge(Status::ok, false, timeout_ms);
    if (isError(status))
        return status;
    if (bytes[6] != reg::marker)
        return Status::invalid_data;
    if (bytes[0] == reg::marker)
        return Status::busy;
    const std::uint8_t count = bytes[5] & 0x7F;
    if (count > HynTouchData::maximumPoints)
        return Status::invalid_data;
    if ((bytes[5] & 0x80) != 0)
    {
        const auto *key = bytes.data() + count * reg::pointBytes + (count > 0 ? 2 : 0);
        data.key_count = 1;
        data.keys[0] = {key[1], key[0] == 0x83};
        return Status::ok; // Vendor key reports are mutually exclusive with coordinates.
    }
    if ((bytes[4] & 0xF0) != 0)
    {
        data.has_gesture = true;
        data.gesture_code = bytes[4]; // Palm/wakeup flags, not the common gesture code table.
        return Status::ok;
    }
    data.has_touch = true;
    data.point_count = count;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto *p = bytes.data() + i * reg::pointBytes + (i > 0 ? 2 : 0);
        auto &point = data.points[i];
        point = compactPoint(p);
        if (point.track_id >= HynTouchData::maximumPoints)
            return Status::invalid_data;
        // First slot accepts event 7 as well; its pressure encoding differs.
        if (i == 0)
        {
            point.pressed = point.pressed || (p[0] & 0x0F) == 0x07;
            point.strength = static_cast<std::uint16_t>((p[3] & 0x1F) + 3);
        }
        else
            point.strength &= 0x7F;
        if (point.pressed)
            ++data.finger_count;
    }
    return Status::ok;
}

Status HynChip::setProximityEnabled(bool enabled, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (config_.series != HynChipSeries::cst36xxes && config_.series != HynChipSeries::cst7xx)
        return Status::unsupported;
    if (mode_ != HynWorkMode::normal)
        return Status::busy;
    const bool wide = config_.series == HynChipSeries::cst36xxes;
    const Status status = command((wide ? reg::proximity36xxes : reg::proximity7xx) |
                                  static_cast<std::uint32_t>(enabled), wide ? 4 : 2, timeout_ms);
    if (isOk(status))
        proximity_enabled_ = enabled;
    return status;
}

Status HynChip::readEsdValue(std::uint32_t &value, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (isSmall(config_.series))
        return Status::unsupported;
    if (mode_ != HynWorkMode::normal && mode_ != HynWorkMode::gesture)
        return Status::busy;
    std::uint8_t bytes[6]{};
    Status status{};
    std::uint32_t result{};
    if (config_.series == HynChipSeries::cst36xxes)
    {
        status = command(reg::esd36xxes, 4, timeout_ms);
        if (isError(status))
            return status;
        delay_.delayMilliseconds(200);
        status = readRegister(reg::esd36xxes, 4, bytes, 1, timeout_ms);
        if (isOk(status) && bytes[0] != 0x20 && bytes[0] != 0xA0)
            status = Status::invalid_data;
        result = bytes[0];
    }
    else if (config_.series == HynChipSeries::cst66xx)
    {
        status = readRegister(reg::esd66xx, 4, bytes, 4, timeout_ms);
        result = le32(bytes);
    }
    else
    {
        if (config_.series == HynChipSeries::cst92xx)
        {
            status = command(reg::esd, 2, timeout_ms);
            if (isError(status))
                return status;
        }
        status = readRegister(reg::esd, 2, bytes, sizeof(bytes), timeout_ms);
        if (isOk(status))
        {
            const auto checksum = static_cast<std::uint16_t>(bytes[0] + bytes[1] + bytes[2] + bytes[3] + 0xA5);
            if (checksum != static_cast<std::uint16_t>((bytes[4] << 8U) | bytes[5]))
                status = Status::invalid_data;
        }
        result = be32(bytes);
    }
    if (isOk(status))
        value = result;
    return status;
}

Status HynChip::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    return timeout_ms == 0 ? Status::invalid_argument : Status::ok;
}

Status HynChip::command(std::uint32_t value, std::size_t size, std::uint32_t timeout_ms) const
{
    std::uint8_t bytes[4]{};
    encode(value, bytes, size);
    return device_.write(bytes, size, timeout_ms);
}

Status HynChip::readRegister(std::uint32_t address, std::size_t address_size,
                            std::uint8_t *data, std::size_t size, std::uint32_t timeout_ms) const
{
    std::uint8_t bytes[4]{};
    encode(address, bytes, address_size);
    // The supplied ESP32 reference uses STOP between address and data. Preserve
    // that transaction shape; no datasheet establishes repeated-start support.
    const Status status = device_.write(bytes, address_size, timeout_ms);
    return isOk(status) ? device_.read(data, size, timeout_ms) : status;
}

Status HynChip::acknowledge(Status result, bool wide, std::uint32_t timeout_ms) const
{
    const Status ack = command(wide ? reg::wideAck : reg::ack, wide ? 4 : 3, timeout_ms);
    // ACK failure takes precedence; caller must never publish unacknowledged data.
    return isError(ack) ? ack : result;
}
}
