#include <pdl/drivers/motor/aw86224/aw86224.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <new>
#include <memory>

#include <pdl/core/log.hpp>

#include "aw86224_registers.hpp"

namespace
{
    namespace reg = pdl::motor::aw86224_registers;

    constexpr std::uint32_t kDefaultTransactionTimeoutMs = 100;
    constexpr std::uint32_t kStandbyTimeoutMs = 200;
    constexpr std::uint32_t kF0DetectionDelayMs = 300;
    constexpr std::uint32_t kMeasurementDelayMs = 3;

    bool isKnownState(std::uint8_t state) noexcept
    {
        switch (state)
        {
        case reg::state_standby:
        case reg::state_continuous:
        case reg::state_ram:
        case reg::state_rtp:
        case reg::state_trigger:
        case reg::state_brake:
            return true;
        default:
            return false;
        }
    }

    pdl::motor::Aw86224State decodeState(std::uint8_t state) noexcept
    {
        switch (state)
        {
        case reg::state_standby:
            return pdl::motor::Aw86224State::standby;
        case reg::state_continuous:
            return pdl::motor::Aw86224State::continuous;
        case reg::state_ram:
            return pdl::motor::Aw86224State::ram;
        case reg::state_rtp:
            return pdl::motor::Aw86224State::rtp;
        case reg::state_trigger:
            return pdl::motor::Aw86224State::trigger;
        case reg::state_brake:
            return pdl::motor::Aw86224State::brake;
        default:
            return pdl::motor::Aw86224State::unknown;
        }
    }

    std::uint8_t sampleRateValue(pdl::motor::Aw86224SampleRate rate) noexcept
    {
        return static_cast<std::uint8_t>(rate);
    }
}

namespace pdl::motor
{
    Aw86224::Aw86224(I2cDevice &device, Delay &delay) noexcept
        : device_(device), delay_(delay)
    {
    }

    Status Aw86224::initialize(const Aw86224Config &config)
    {
        if (initialized_)
            return Status::already_initialized;

        const auto sample_rate = sampleRateValue(config.sample_rate);
        if (sample_rate > 2U)
            return Status::invalid_argument;

        Status status = device_.initialize();
        if (isError(status))
        {
            PDL_LOGE("Failed to initialize AW86224 transport: %s", statusName(status));
            return status;
        }
        initialized_ = true;

        const auto fail = [this](Status failure)
        {
            const Status cleanup_status = device_.deinitialize();
            if (isError(cleanup_status))
            {
                PDL_LOGE(
                    "Failed to clean up AW86224 transport: %s",
                    statusName(cleanup_status));
            }
            initialized_ = false;
            return failure;
        };

        std::uint8_t chip_id{};
        status = readChipId(chip_id);
        if (isError(status))
            return fail(status);
        // The reference implementation identifies AW86224 by reserved ID bits.
        if ((chip_id & reg::chipid_reserved_mask) != 0U)
        {
            PDL_LOGE("Unexpected AW86224 chip ID: 0x%02X", static_cast<unsigned int>(chip_id));
            return fail(Status::device_not_found);
        }

        status = writeRegister(reg::srst, 0xAA, kDefaultTransactionTimeoutMs);
        if (isOk(status))
            delay_.delayMilliseconds(1);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::syscrtl2,
                0x03,
                sample_rate,
                kDefaultTransactionTimeoutMs);
        }
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::pwmcfg3,
                reg::dc_protection_bit,
                config.dc_protection ? reg::dc_protection_bit : 0U,
                kDefaultTransactionTimeoutMs);
        }
        if (isOk(status))
            status = setGainBypass(true, kDefaultTransactionTimeoutMs);
        if (isOk(status))
            status = setGain(config.gain, kDefaultTransactionTimeoutMs);
        if (isError(status))
        {
            PDL_LOGE("AW86224 initialization failed: %s", statusName(status));
            return fail(status);
        }

        calibrated_f0_tenths_hz_ = 0;
        PDL_LOGI("AW86224 initialized: chip ID=0x%02X", static_cast<unsigned int>(chip_id));
        return Status::ok;
    }

    Status Aw86224::deinitialize()
    {
        if (!initialized_)
            return Status::not_initialized;

        const Status stop_status = stop(kDefaultTransactionTimeoutMs);
        const Status transport_status = device_.deinitialize();
        if (isError(transport_status))
        {
            PDL_LOGE("Failed to deinitialize AW86224 transport: %s", statusName(transport_status));
            return transport_status;
        }

        initialized_ = false;
        PDL_LOGI("AW86224 deinitialized");
        return stop_status;
    }

    Status Aw86224::readChipId(std::uint8_t &chip_id, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t value{};
        const Status status = readRegister(reg::chipid, value, timeout_ms);
        if (isOk(status))
            chip_id = value;
        return status;
    }

    Status Aw86224::loadWaveform(
        const std::uint8_t *waveform,
        std::size_t size,
        std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (waveform == nullptr || size == 0U || size > 0xFFFFU)
            return Status::invalid_argument;

        Status status = setClock(true, timeout_ms);
        if (isOk(status))
            delay_.delayMilliseconds(1);

        std::uint8_t value{};
        if (isOk(status))
            status = readRegister(reg::rtpcfg1, value, timeout_ms);
        if (isOk(status))
        {
            status = writeRegister(
                reg::rtpcfg1,
                static_cast<std::uint8_t>((value & 0xF0U) | 0x08U),
                timeout_ms);
        }
        if (isOk(status))
            status = writeRegister(reg::rtpcfg2, 0, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::ramaddrh, 0x08, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::ramaddrl, 0x00, timeout_ms);
        if (isOk(status))
            status = writeBurst(reg::ramdata, waveform, size, timeout_ms);

        const Status clock_status = setClock(false, timeout_ms);
        if (isOk(status) && isError(clock_status))
            status = clock_status;
        if (isError(status))
            PDL_LOGE("AW86224 waveform load failed: %s", statusName(status));
        else
            PDL_LOGI("AW86224 waveform loaded: %u bytes", static_cast<unsigned int>(size));
        return status;
    }

    Status Aw86224::setGain(std::uint8_t gain, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        const Status status = writeRegister(reg::playcfg2, gain, timeout_ms);
        if (isOk(status))
            gain_ = gain;
        return status;
    }

    Status Aw86224::playRam(
        std::uint8_t waveform_id,
        std::uint8_t loop,
        bool auto_brake,
        std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (waveform_id < minimumWaveformId || waveform_id > maximumWaveformId)
            return Status::invalid_argument;
        if (loop > 15U)
            loop = 15U;

        Status status = stop(timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::wavcfg1, waveform_id, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::wavcfg2, 0, timeout_ms);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::wavcfg9,
                reg::loop_field_mask,
                static_cast<std::uint8_t>(loop << 4U),
                timeout_ms);
        }
        if (isOk(status))
            status = setPlayMode(Aw86224PlayMode::ram, timeout_ms);
        if (isOk(status))
            status = setAutoBrake(auto_brake, timeout_ms);
        if (isOk(status))
            status = setGainBypass(true, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::playcfg2, gain_, timeout_ms);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::playcfg4,
                reg::go_bit,
                reg::go_bit,
                timeout_ms);
        }
        if (isOk(status))
            PDL_LOGD("AW86224 RAM playback started: id=%u, loop=%u", waveform_id, loop);
        return status;
    }

    Status Aw86224::playRtp(
        const std::uint8_t *data,
        std::size_t size,
        bool auto_brake,
        std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (data == nullptr || size == 0U || size > 0xFFFFU)
            return Status::invalid_argument;

        Status status = stop(timeout_ms);
        if (isOk(status))
            status = setPlayMode(Aw86224PlayMode::rtp, timeout_ms);
        if (isOk(status))
            status = setAutoBrake(auto_brake, timeout_ms);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::playcfg4,
                reg::go_bit,
                reg::go_bit,
                timeout_ms);
        }
        if (isOk(status))
            status = waitForState(reg::state_rtp, timeout_ms);
        if (isOk(status))
            status = writeBurst(reg::rtpdata, data, size, timeout_ms);
        if (isOk(status))
            PDL_LOGD("AW86224 RTP playback started: %u bytes", static_cast<unsigned int>(size));
        return status;
    }

    Status Aw86224::playContinuous(
        std::uint32_t f0_tenths_hz,
        std::uint32_t duration_ms,
        std::uint8_t strength,
        std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (f0_tenths_hz == 0U)
            return Status::invalid_argument;
        if (strength > 127U)
            strength = 127U;

        Status status = stop(timeout_ms);
        if (isOk(status))
            status = setPlayMode(Aw86224PlayMode::continuous, timeout_ms);
        if (isOk(status))
            status = updateRegisterBits(reg::contcfg1, reg::f0_detect_bit, 0, timeout_ms);
        if (isOk(status))
            status = updateRegisterBits(reg::contcfg6, reg::f0_tracking_bit, 0, timeout_ms);
        if (isOk(status))
            status = setAutoBrake(false, timeout_ms);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::contcfg6,
                reg::continuous_strength_mask,
                strength,
                timeout_ms);
        }

        const std::uint32_t width_value = 240000U / f0_tenths_hz;
        const std::uint32_t bounded_width = width_value > 31U ? width_value - 31U : 0U;
        const auto drive_width = static_cast<std::uint8_t>(std::min<std::uint32_t>(bounded_width, 255U));
        if (isOk(status))
            status = writeRegister(reg::contcfg3, drive_width, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::contcfg8, 0x04, timeout_ms);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::contcfg7,
                reg::continuous_strength_mask,
                strength,
                timeout_ms);
        }
        if (isOk(status))
            status = writeRegister(reg::contcfg9, 0x06, timeout_ms);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::playcfg4,
                reg::go_bit,
                reg::go_bit,
                timeout_ms);
        }
        if (isError(status))
            return status;

        PDL_LOGD("AW86224 continuous playback started");
        if (duration_ms == 0U)
            return Status::ok;

        delay_.delayMilliseconds(duration_ms);
        return stop(timeout_ms);
    }

    Status Aw86224::stop(std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        Status status = updateRegisterBits(
            reg::playcfg4,
            reg::stop_bit,
            reg::stop_bit,
            timeout_ms);
        if (isError(status))
            return status;

        status = waitForState(reg::state_standby, kStandbyTimeoutMs);
        if (isOk(status))
            return Status::ok;

        PDL_LOGW("AW86224 standby wait timed out, forcing standby");
        status = setForceStandby(true, timeout_ms);
        if (isError(status))
            return status;
        const Status wait_status = waitForState(reg::state_standby, 100);
        const Status restore_status = setForceStandby(false, timeout_ms);
        if (isError(wait_status))
            return wait_status;
        return restore_status;
    }

    Status Aw86224::detectF0(std::uint32_t &f0_tenths_hz, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        Status status = stop(timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::trimcfg3, 0, timeout_ms);
        if (isOk(status))
            status = setPlayMode(Aw86224PlayMode::continuous, timeout_ms);
        if (isOk(status))
            status = updateRegisterBits(reg::contcfg1, reg::f0_detect_bit, reg::f0_detect_bit, timeout_ms);
        if (isOk(status))
            status = updateRegisterBits(reg::contcfg6, reg::f0_tracking_bit, reg::f0_tracking_bit, timeout_ms);
        if (isOk(status))
            status = setAutoBrake(true, timeout_ms);

        const std::uint32_t expected = calibrated_f0_tenths_hz_ != 0U
                                           ? calibrated_f0_tenths_hz_
                                           : 1700U;
        const std::uint32_t width_value = 240000U / expected;
        const std::uint32_t bounded_width = width_value > 31U ? width_value - 31U : 0U;
        const auto drive_width = static_cast<std::uint8_t>(std::min<std::uint32_t>(bounded_width, 255U));
        if (isOk(status))
            status = writeRegister(reg::contcfg6, 0xFF, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::contcfg7, 0x7F, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::contcfg8, 0x04, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::contcfg9, 0x06, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::contcfg11, 0x0F, timeout_ms);
        if (isOk(status))
            status = writeRegister(reg::contcfg3, drive_width, timeout_ms);
        if (isOk(status))
        {
            status = updateRegisterBits(
                reg::playcfg4,
                reg::go_bit,
                reg::go_bit,
                timeout_ms);
        }
        if (isOk(status))
            delay_.delayMilliseconds(kF0DetectionDelayMs);

        std::uint8_t high{};
        std::uint8_t low{};
        std::uint32_t measured{};
        if (isOk(status))
            status = readRegister(reg::contrd14, high, timeout_ms);
        if (isOk(status))
            status = readRegister(reg::contrd15, low, timeout_ms);
        if (isOk(status))
        {
            const std::uint32_t raw =
                (static_cast<std::uint32_t>(high) << 8U) | low;
            if (raw == 0U)
                status = Status::invalid_data;
            else
                measured = 3840000U / raw;
        }

        const Status disable_detection = updateRegisterBits(
            reg::contcfg1,
            reg::f0_detect_bit,
            0,
            timeout_ms);
        const Status disable_brake = setAutoBrake(false, timeout_ms);
        const Status stop_status = stop(timeout_ms);
        if (isOk(status))
        {
            if (isError(disable_detection))
                status = disable_detection;
            else if (isError(disable_brake))
                status = disable_brake;
            else if (isError(stop_status))
                status = stop_status;
        }
        if (isOk(status))
        {
            f0_tenths_hz = measured;
            PDL_LOGI(
                "AW86224 F0 detected: %u.%u Hz",
                static_cast<unsigned int>(measured / 10U),
                static_cast<unsigned int>(measured % 10U));
        }
        return status;
    }

    Status Aw86224::calibrateF0(
        std::uint32_t expected_f0_tenths_hz,
        std::uint32_t measured_f0_tenths_hz,
        std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (expected_f0_tenths_hz == 0U || measured_f0_tenths_hz == 0U)
            return Status::invalid_argument;

        const std::uint64_t minimum =
            static_cast<std::uint64_t>(expected_f0_tenths_hz) * 93U / 100U;
        const std::uint64_t maximum =
            static_cast<std::uint64_t>(expected_f0_tenths_hz) * 107U / 100U;
        if (measured_f0_tenths_hz < minimum || measured_f0_tenths_hz > maximum)
            return Status::invalid_argument;

        const auto difference = static_cast<std::int64_t>(measured_f0_tenths_hz) -
                                static_cast<std::int64_t>(expected_f0_tenths_hz);
        const auto denominator = static_cast<std::int64_t>(expected_f0_tenths_hz) * 24LL;
        std::int64_t step = (100000LL * difference) / denominator;
        if (step >= 0)
            step = 32LL + (step % 10LL >= 5LL ? step / 10LL + 1LL : step / 10LL);
        else
            step = 32LL + (step % 10LL <= -5LL ? step / 10LL - 1LL : step / 10LL);

        const std::uint8_t calibration = static_cast<std::uint8_t>(
            (step > 31LL ? step - 32LL : step + 32LL) & 0x3FLL);
        const Status status = writeRegister(reg::trimcfg3, calibration, timeout_ms);
        if (isOk(status))
        {
            calibrated_f0_tenths_hz_ = measured_f0_tenths_hz;
            PDL_LOGI("AW86224 F0 calibration value: 0x%02X", calibration);
        }
        return status;
    }

    Status Aw86224::measureResistanceMilliohms(
        std::uint32_t &resistance_milliohms,
        std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint8_t previous_gain{};
        Status status = readRegister(reg::syscrtl7, previous_gain, timeout_ms);
        const std::uint8_t saved_gain = static_cast<std::uint8_t>(previous_gain & reg::gain_field_mask);
        if (isOk(status))
            status = updateRegisterBits(reg::syscrtl7, reg::gain_field_mask, 5U, timeout_ms);
        if (isOk(status))
            status = setClock(true, timeout_ms);
        if (isOk(status))
            status = updateRegisterBits(reg::detcfg1, reg::detection_rl_bit, reg::detection_rl_bit, timeout_ms);
        if (isOk(status))
            status = updateRegisterBits(reg::detcfg2, reg::detection_start_rl_bit, reg::detection_start_rl_bit, timeout_ms);
        if (isOk(status))
            delay_.delayMilliseconds(kMeasurementDelayMs);

        std::uint8_t high{};
        std::uint8_t low{};
        std::uint32_t measured{};
        if (isOk(status))
            status = readRegister(reg::det_rl, high, timeout_ms);
        if (isOk(status))
            status = readRegister(reg::det_lo, low, timeout_ms);
        if (isOk(status))
        {
            const std::uint32_t raw = (static_cast<std::uint32_t>(high) << 2U) | (low & 0x03U);
            measured = (raw * 678U) / (1024U * 10U);
        }

        const Status clear_detection = updateRegisterBits(reg::detcfg1, reg::detection_rl_bit, 0, timeout_ms);
        const Status clock_status = setClock(false, timeout_ms);
        const Status restore_status = updateRegisterBits(reg::syscrtl7, reg::gain_field_mask, saved_gain, timeout_ms);
        if (isOk(status))
        {
            if (isError(clear_detection))
                status = clear_detection;
            else if (isError(clock_status))
                status = clock_status;
            else if (isError(restore_status))
                status = restore_status;
        }
        if (isOk(status))
        {
            resistance_milliohms = measured;
            PDL_LOGI("AW86224 LRA resistance: %u mOhm", static_cast<unsigned int>(measured));
        }
        return status;
    }

    Status Aw86224::measureBatteryVoltageMv(
        std::uint32_t &voltage_mv,
        std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        Status status = setClock(true, timeout_ms);
        if (isOk(status))
            status = updateRegisterBits(reg::detcfg2, reg::detection_vbat_bit, reg::detection_vbat_bit, timeout_ms);
        if (isOk(status))
            delay_.delayMilliseconds(kMeasurementDelayMs);

        std::uint8_t high{};
        std::uint8_t low{};
        std::uint32_t measured{};
        if (isOk(status))
            status = readRegister(reg::det_vbat, high, timeout_ms);
        if (isOk(status))
            status = readRegister(reg::det_lo, low, timeout_ms);
        if (isOk(status))
        {
            const std::uint32_t raw =
                (static_cast<std::uint32_t>(high) << 2U) | ((low >> 4U) & 0x03U);
            measured = (raw * 6100U) / 1024U;
        }

        const Status clock_status = setClock(false, timeout_ms);
        if (isOk(status) && isError(clock_status))
            status = clock_status;
        if (isOk(status))
        {
            voltage_mv = measured;
            PDL_LOGI("AW86224 VBAT: %u mV", static_cast<unsigned int>(measured));
        }
        return status;
    }

    Status Aw86224::readState(std::uint8_t &state, std::uint32_t timeout_ms) const
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        std::uint8_t value{};
        const Status status = readRegister(reg::glbrd5, value, timeout_ms);
        if (isOk(status))
            state = static_cast<std::uint8_t>(value & reg::state_mask);
        return status;
    }

    Status Aw86224::readState(Aw86224State &state, std::uint32_t timeout_ms) const
    {
        std::uint8_t raw{};
        const Status status = readState(raw, timeout_ms);
        if (isError(status))
            return status;
        if (!isKnownState(raw))
            return Status::invalid_data;
        state = decodeState(raw);
        return Status::ok;
    }

    Status Aw86224::isPlaying(bool &playing, std::uint32_t timeout_ms) const
    {
        std::uint8_t state{};
        const Status status = readState(state, timeout_ms);
        if (isOk(status))
            playing = state != reg::state_standby;
        return status;
    }

    Status Aw86224::waitForCompletion(std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        return waitForState(reg::state_standby, timeout_ms);
    }

    Status Aw86224::playRamShort(
        std::uint8_t waveform_id,
        bool auto_brake,
        std::uint32_t timeout_ms)
    {
        return playRam(waveform_id, 0, auto_brake, timeout_ms);
    }

    Status Aw86224::playRamLong(
        std::uint8_t waveform_id,
        std::uint8_t loop,
        bool auto_brake,
        std::uint32_t timeout_ms)
    {
        const std::uint8_t actual_loop =
            loop == 0U ? 15U : (loop > 14U ? 14U : loop);
        return playRam(waveform_id, actual_loop, auto_brake, timeout_ms);
    }

    Status Aw86224::checkReady(std::uint32_t timeout_ms) const noexcept
    {
        if (!initialized_)
            return Status::not_initialized;
        if (timeout_ms == 0U)
            return Status::invalid_argument;
        return Status::ok;
    }

    Status Aw86224::readRegister(
        std::uint8_t address,
        std::uint8_t &value,
        std::uint32_t timeout_ms) const
    {
        if (timeout_ms == 0U)
            return Status::invalid_argument;
        std::uint8_t result{};
        const Status status = device_.writeRead(
            &address,
            sizeof(address),
            &result,
            sizeof(result),
            timeout_ms);
        if (isOk(status))
            value = result;
        return status;
    }

    Status Aw86224::writeRegister(
        std::uint8_t address,
        std::uint8_t value,
        std::uint32_t timeout_ms) const
    {
        if (timeout_ms == 0U)
            return Status::invalid_argument;
        const std::uint8_t data[]{address, value};
        return device_.write(data, sizeof(data), timeout_ms);
    }

    Status Aw86224::writeBurst(
        std::uint8_t address,
        const std::uint8_t *data,
        std::size_t size,
        std::uint32_t timeout_ms) const
    {
        if (timeout_ms == 0U)
            return Status::invalid_argument;
        if (data == nullptr || size == 0U || size == std::numeric_limits<std::size_t>::max())
            return Status::invalid_argument;

        std::unique_ptr<std::uint8_t[]> buffer(
            new (std::nothrow) std::uint8_t[size + 1U]);
        if (buffer == nullptr)
            return Status::no_memory;
        buffer[0] = address;
        std::copy(data, data + size, buffer.get() + 1U);
        return device_.write(buffer.get(), size + 1U, timeout_ms);
    }

    Status Aw86224::updateRegisterBits(
        std::uint8_t address,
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
        if (updated == previous)
            return Status::ok;
        return writeRegister(address, updated, timeout_ms);
    }

    Status Aw86224::waitForState(std::uint8_t expected_state, std::uint32_t timeout_ms)
    {
        if (timeout_ms == 0U)
            return Status::invalid_argument;
        std::uint32_t elapsed = 0;
        while (elapsed < timeout_ms)
        {
            const std::uint32_t transaction_timeout =
                std::min<std::uint32_t>(kDefaultTransactionTimeoutMs, timeout_ms - elapsed);
            std::uint8_t state{};
            const Status status = readState(state, transaction_timeout);
            if (isError(status))
                return status;
            if (state == expected_state)
                return Status::ok;
            delay_.delayMilliseconds(1);
            ++elapsed;
        }
        return Status::timeout;
    }

    Status Aw86224::setPlayMode(Aw86224PlayMode mode, std::uint32_t timeout_ms) const
    {
        const auto value = static_cast<std::uint8_t>(mode);
        if (value > static_cast<std::uint8_t>(Aw86224PlayMode::continuous))
            return Status::invalid_argument;
        return updateRegisterBits(reg::playcfg3, reg::play_mode_mask, value, timeout_ms);
    }

    Status Aw86224::setAutoBrake(bool enabled, std::uint32_t timeout_ms) const
    {
        return updateRegisterBits(
            reg::playcfg3,
            reg::auto_brake_bit,
            enabled ? reg::auto_brake_bit : 0U,
            timeout_ms);
    }

    Status Aw86224::setClock(bool enabled, std::uint32_t timeout_ms) const
    {
        return updateRegisterBits(
            reg::syscrtl1,
            reg::clock_bit,
            enabled ? reg::clock_bit : 0U,
            timeout_ms);
    }

    Status Aw86224::setGainBypass(bool enabled, std::uint32_t timeout_ms) const
    {
        return updateRegisterBits(
            reg::syscrtl7,
            reg::gain_bypass_bit,
            enabled ? reg::gain_bypass_bit : 0U,
            timeout_ms);
    }

    Status Aw86224::setForceStandby(bool enabled, std::uint32_t timeout_ms) const
    {
        return updateRegisterBits(
            reg::syscrtl2,
            reg::force_standby_bit,
            enabled ? reg::force_standby_bit : 0U,
            timeout_ms);
    }
}
