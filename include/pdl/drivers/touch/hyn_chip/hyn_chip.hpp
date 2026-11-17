#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <pdl/core/status.hpp>
#include <pdl/interfaces/delay.hpp>
#include <pdl/interfaces/i2c_device.hpp>

namespace pdl::touch
{
enum class HynChipSeries : std::uint8_t
{
    cst3xx, cst3240, cst66xx, cst36xxes, cst7xx, cst8xxT, cst92xx, cst226se
};

enum class HynWorkMode : std::uint8_t
{
    normal, gesture, low_power, deep_sleep
};

struct HynChipConfig
{
    HynChipSeries series{HynChipSeries::cst226se};
    // Exact firmware-reported type, not necessarily the marketing part number.
    // Required for CST3xx/7xx/8xxT: the reference has no verified ID allowlist.
    // Optional additional exact match for the other families (0 uses their
    // reference identity/signature check). No automatic family detection.
    std::uint32_t expected_chip_type{};
};

struct HynChipInfo
{
    std::uint32_t chip_type{};
    std::uint32_t project_id{};
    std::uint32_t firmware_version{};
    std::uint32_t firmware_checksum{}; // Only CST92xx exposes this in normal mode.
    std::uint16_t x_resolution{};     // 0 means unavailable (CST7xx/8xxT).
    std::uint16_t y_resolution{};
    std::uint16_t sensor_tx_count{};
    std::uint8_t sensor_rx_count{};
    std::uint8_t key_count{};
};

struct HynTouchPoint
{
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint16_t strength{}; // Raw reference value; 0 if unavailable, no fake pressure.
    std::uint8_t track_id{};
    bool pressed{};
};

struct HynKeyData
{
    std::uint8_t id{}; // Raw controller key ID encoding, family dependent.
    bool pressed{};
};

struct HynTouchData
{
    static constexpr std::size_t maximumPoints = 5;
    // Only update the corresponding application state when its has_* is true.
    bool has_touch{};
    bool has_gesture{};
    bool has_proximity{};
    bool proximity_near{};
    std::uint8_t gesture_code{}; // Raw family-specific code (no gesture map).
    std::uint8_t finger_count{}; // Number of pressed points.
    std::uint8_t point_count{};  // Includes explicit release records.
    std::uint8_t key_count{};
    std::array<HynTouchPoint, maximumPoints> points{};
    std::array<HynKeyData, maximumPoints> keys{};
};

class HynChip
{
public:
    static constexpr std::uint32_t defaultI2cFrequencyHz = 200000;
    [[nodiscard]] static constexpr std::uint16_t defaultI2cAddress(HynChipSeries series) noexcept
    {
        switch (series)
        {
        case HynChipSeries::cst3xx: return 0x1A;
        case HynChipSeries::cst66xx:
        case HynChipSeries::cst36xxes: return 0x58;
        case HynChipSeries::cst7xx:
        case HynChipSeries::cst8xxT: return 0x15;
        case HynChipSeries::cst3240:
        case HynChipSeries::cst92xx:
        case HynChipSeries::cst226se: return 0x5A;
        }
        return 0; // Invalid enum; initialize() rejects it.
    }

    // BSP owns power, reset (including startup delay), INT and task signaling.
    // Device and delay must outlive this object. Serialize all calls externally.
    explicit HynChip(I2cDevice &device, Delay &delay) noexcept;
    HynChip(const HynChip &) = delete;
    HynChip &operator=(const HynChip &) = delete;

    [[nodiscard]] Status initialize(const HynChipConfig &config = {}, std::uint32_t timeout_ms = 100);
    // Also releases a transport retained after failed initialization cleanup.
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
    [[nodiscard]] HynWorkMode workMode() const noexcept { return mode_; }
    [[nodiscard]] Status readChipInfo(HynChipInfo &info) const;

    // Call in task context after falling-edge/low INT, not from an ISR.
    // busy: consumed/no fresh report, keep input state. Successful zero-contact
    // touch report: release. Outputs remain unchanged on any error, including
    // ACK failure. Raw coordinates; orientation/key-coordinate mapping is BSP policy.
    [[nodiscard]] Status readTouchData(HynTouchData &data, std::uint32_t timeout_ms = 100) const;
    // Low power is supported only by CST66xx/36xxes/92xx. Deep sleep needs
    // deinitialize -> BSP hardware reset/startup delay -> initialize to wake.
    // CST8xxT also requires that sequence to leave gesture mode.
    // A failed multi-command mode change invalidates the session; reinitialize
    // after BSP reset. timeout_ms bounds each bus transfer, not the whole method.
    [[nodiscard]] Status setWorkMode(HynWorkMode mode, std::uint32_t timeout_ms = 100);
    // Only CST36xxes and CST7xx have unambiguous enable commands in the source.
    [[nodiscard]] Status setProximityEnabled(bool enabled, std::uint32_t timeout_ms = 100);
    // Raw ESD heartbeat/status; caller decides health/recovery policy. No GPIO
    // reset is performed. Unsupported on CST7xx/8xxT (vendor stubs).
    [[nodiscard]] Status readEsdValue(std::uint32_t &value, std::uint32_t timeout_ms = 100) const;

private:
    [[nodiscard]] Status checkReady(std::uint32_t timeout_ms) const noexcept;
    [[nodiscard]] Status fetchChipInfo(HynChipInfo &info, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status applyMode(HynWorkMode mode, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status unlock92xx(std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readCompactReport(HynTouchData &data, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readWideReport(HynTouchData &data, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readSmallReport(HynTouchData &data, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status read92xxReport(HynTouchData &data, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status command(std::uint32_t value, std::size_t size, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status readRegister(std::uint32_t address, std::size_t address_size,
                                      std::uint8_t *data, std::size_t size, std::uint32_t timeout_ms) const;
    [[nodiscard]] Status acknowledge(Status result, bool wide, std::uint32_t timeout_ms) const;

    I2cDevice &device_;
    Delay &delay_;
    HynChipConfig config_{};
    HynChipInfo info_{};
    HynWorkMode mode_{HynWorkMode::normal};
    bool transport_initialized_{};
    bool initialized_{};
    bool proximity_enabled_{};
};
}
