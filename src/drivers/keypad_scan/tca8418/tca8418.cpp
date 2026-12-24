#include <pdl/drivers/keypad_scan/tca8418/tca8418.hpp>

#include <pdl/core/log.hpp>

#include "tca8418_registers.hpp"

namespace pdl::keypad_scan
{
namespace reg = tca8418_registers;

Status Tca8418::initialize(const Tca8418Config &config, std::uint32_t timeout_ms)
{
    if (initialized_)
        return Status::already_initialized;
    if (timeout_ms == 0U || config.row_mask == 0U || config.column_mask == 0U ||
        config.column_mask > reg::columnMask)
        return Status::invalid_argument;

    Status status = device_.initialize();
    if (isError(status))
        return status;

    // No chip ID register. Check the FIFO count before writing anything,
    // then verify the programmed fields by readback.
    std::uint8_t count{};
    FifoBytes discarded{};
    status = readEventCount(count, timeout_ms);
    if (isOk(status))
        status = popEvents(discarded, count, timeout_ms);
    if (isOk(status))
        status = configureBits(reg::keypadRows, 0xFF, config.row_mask, timeout_ms);
    if (isOk(status))
        status = configureColumns(config.column_mask, timeout_ms);
    if (isOk(status))
        status = configureBits(reg::config, reg::keyInterruptEnable,
                               config.key_interrupt_enabled ? reg::keyInterruptEnable : 0U,
                               timeout_ms);
    if (isError(status))
    {
        const Status cleanup = device_.deinitialize();
        if (isError(cleanup))
            PDL_LOGE("TCA8418 transport cleanup failed: %s", statusName(cleanup));
        PDL_LOGE("TCA8418 initialization failed: %s", statusName(status));
        return status;
    }

    column_mask_ = config.column_mask;
    initialized_ = true;
    PDL_LOGI("TCA8418 initialized, rows 0x%02X, columns 0x%03X",
             static_cast<unsigned int>(config.row_mask),
             static_cast<unsigned int>(column_mask_));
    return Status::ok;
}

Status Tca8418::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;
    const Status status = device_.deinitialize();
    if (isOk(status))
    {
        initialized_ = false;
        column_mask_ = 0;
        PDL_LOGI("TCA8418 deinitialized");
    }
    return status;
}

Status Tca8418::readKeyEvents(Tca8418KeyEvents &events, std::uint32_t timeout_ms) const
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;

    // The FIFO count is authoritative even if the INT edge was missed.
    std::uint8_t count{};
    Status status = readEventCount(count, timeout_ms);
    if (isError(status))
        return status;
    if (count == 0U)
    {
        // Recheck for a key that arrived while clearing a stale interrupt.
        status = writeRegister(reg::interruptStatus, reg::keyInterrupt, timeout_ms);
        if (isError(status))
            return status;
        status = readEventCount(count, timeout_ms);
        if (isError(status))
            return status;
    }

    FifoBytes bytes{};
    if (count != 0U)
    {
        status = popEvents(bytes, count, timeout_ms);
        if (isError(status))
            return status;
    }

    Tca8418KeyEvents batch{};
    for (std::uint8_t i = 0; i < count; ++i)
    {
        const std::uint8_t raw = bytes[i];
        const std::uint8_t code = raw & reg::codeMask;
        if (code >= 97U && code <= 114U)
            continue; // GPI events share the FIFO.
        if (code == 0U || code > 80U)
            return Status::invalid_data;

        // Key numbering has a fixed stride of ten even on sparse matrices.
        auto &event = batch.events[batch.count++];
        event.code = code;
        event.row = static_cast<std::uint8_t>((code - 1U) / 10U);
        event.column = static_cast<std::uint8_t>((code - 1U) % 10U);
        event.pressed = (raw & reg::pressMask) != 0U;
    }
    events = batch;
    return Status::ok;
}

Status Tca8418::lockKeypad(std::uint16_t keep_columns, std::uint32_t timeout_ms)
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U || (keep_columns & column_mask_) != keep_columns)
        return Status::invalid_argument;
    return configureColumns(keep_columns, timeout_ms);
}

Status Tca8418::unlockKeypad(std::uint32_t timeout_ms)
{
    return lockKeypad(column_mask_, timeout_ms);
}

Status Tca8418::configureColumns(std::uint16_t columns, std::uint32_t timeout_ms) const
{
    const Status status = configureBits(
        reg::keypadColumnsLow, 0xFF, static_cast<std::uint8_t>(columns), timeout_ms);
    if (isError(status))
        return status;
    return configureBits(reg::keypadColumnsHigh, reg::highColumnMask,
                         static_cast<std::uint8_t>(columns >> 8U), timeout_ms);
}

Status Tca8418::readEventCount(std::uint8_t &count, std::uint32_t timeout_ms) const
{
    std::uint8_t value{};
    const Status status = readRegister(reg::keyLockEventCount, value, timeout_ms);
    if (isError(status))
        return status;
    value &= reg::eventCountMask;
    if (value > Tca8418KeyEvents::capacity)
        return Status::invalid_data;
    count = value;
    return Status::ok;
}

Status Tca8418::popEvents(
    FifoBytes &bytes, std::uint8_t count, std::uint32_t timeout_ms) const
{
    // Only KEY_EVENT_A advances the FIFO. Acknowledge the snapshot before
    // decoding so even an invalid key code cannot leave INT asserted.
    for (std::uint8_t i = 0; i < count; ++i)
    {
        const Status status = readRegister(reg::keyEventA, bytes[i], timeout_ms);
        if (isError(status))
            return status;
    }
    return writeRegister(reg::interruptStatus, reg::keyInterrupt, timeout_ms);
}

Status Tca8418::configureBits(
    std::uint8_t address, std::uint8_t mask, std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t current{};
    Status status = readRegister(address, current, timeout_ms);
    if (isError(status))
        return status;
    const auto updated = static_cast<std::uint8_t>((current & ~mask) | (value & mask));
    if (updated == current)
        return Status::ok;
    status = writeRegister(address, updated, timeout_ms);
    if (isError(status))
        return status;
    status = readRegister(address, current, timeout_ms);
    if (isError(status))
        return status;
    return (current & mask) == (updated & mask) ? Status::ok : Status::invalid_data;
}

Status Tca8418::readRegister(
    std::uint8_t address, std::uint8_t &value, std::uint32_t timeout_ms) const
{
    std::uint8_t result{};
    const Status status = device_.writeRead(&address, 1, &result, 1, timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Tca8418::writeRegister(
    std::uint8_t address, std::uint8_t value, std::uint32_t timeout_ms) const
{
    const std::uint8_t bytes[]{address, value};
    return device_.write(bytes, sizeof(bytes), timeout_ms);
}
}
