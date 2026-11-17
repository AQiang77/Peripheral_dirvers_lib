#include <pdl/drivers/motor/drv2605/drv2605.hpp>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <pdl/core/log.hpp>

#include "drv2605_registers.hpp"

namespace
{
namespace reg = pdl::motor::drv2605_registers;

bool isSupportedDevice(pdl::motor::Drv2605DeviceId device_id) noexcept
{
    using pdl::motor::Drv2605DeviceId;
    switch (device_id)
    {
    case Drv2605DeviceId::drv2604:
    case Drv2605DeviceId::drv2605:
    case Drv2605DeviceId::drv2604l:
    case Drv2605DeviceId::drv2605l:
    case Drv2605DeviceId::drv2605x:
        return true;
    default:
        return false;
    }
}

bool isValidMode(pdl::motor::Drv2605Mode mode) noexcept
{
    using pdl::motor::Drv2605Mode;
    switch (mode)
    {
    case Drv2605Mode::internal_trigger:
    case Drv2605Mode::external_trigger_edge:
    case Drv2605Mode::external_trigger_level:
    case Drv2605Mode::pwm_analog:
    case Drv2605Mode::audio_to_vibe:
    case Drv2605Mode::real_time_playback:
    case Drv2605Mode::diagnostics:
    case Drv2605Mode::auto_calibration:
    case Drv2605Mode::standby:
        return true;
    default:
        return false;
    }
}

void delayMilliseconds(std::uint32_t milliseconds)
{
    TickType_t ticks = pdMS_TO_TICKS(milliseconds);
    if (ticks == 0)
        ticks = 1;
    vTaskDelay(ticks);
}
}

namespace pdl::motor
{
Drv2605::Drv2605(I2cDevice &device) noexcept
    : device_(device)
{
}

Status Drv2605::initialize(const Drv2605Config &config)
{
    if (initialized_)
        return Status::already_initialized;
    if (config.waveform_library > 7U ||
        (config.actuator != Drv2605Actuator::erm &&
         config.actuator != Drv2605Actuator::lra))
    {
        return Status::invalid_argument;
    }

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize DRV2605 transport: %s", statusName(status));
        return status;
    }
    initialized_ = true;

    const auto fail = [this](Status failure) {
        const Status cleanup_status = device_.deinitialize();
        if (isError(cleanup_status))
        {
            PDL_LOGE(
                "Failed to clean up DRV2605 transport: %s",
                statusName(cleanup_status));
        }
        initialized_ = false;
        return failure;
    };

    Drv2605DeviceId device_id{Drv2605DeviceId::unknown};
    status = readDeviceId(device_id);
    if (isError(status))
        return fail(status);
    if (!isSupportedDevice(device_id))
    {
        PDL_LOGE(
            "Unexpected DRV2605-family device ID: 0x%02X",
            static_cast<unsigned int>(device_id));
        return fail(Status::device_not_found);
    }

    status = setMode(Drv2605Mode::internal_trigger);
    if (isOk(status))
        status = writeRegister(reg::realtime_input, rtpStop, 100);
    if (isOk(status))
        status = clearSequence();
    if (isOk(status))
        status = writeRegister(reg::waveform_sequence_1, minimumEffectId, 100);
    if (isOk(status))
        status = writeRegister(reg::overdrive_time, 0, 100);
    if (isOk(status))
        status = writeRegister(reg::sustain_positive_time, 0, 100);
    if (isOk(status))
        status = writeRegister(reg::sustain_negative_time, 0, 100);
    if (isOk(status))
        status = writeRegister(reg::brake_time, 0, 100);
    if (isOk(status))
        status = writeRegister(reg::audio_maximum_input, 0x64, 100);
    if (isOk(status))
        status = setActuatorType(config.actuator);
    if (isOk(status))
        status = selectWaveformLibrary(config.waveform_library);
    if (isOk(status))
        status = setRatedVoltageRegister(config.rated_voltage_register);
    if (isOk(status))
        status = setOverdriveClampRegister(config.overdrive_clamp_register);
    if (isOk(status))
        status = setOpenLoop(config.open_loop, config.actuator);
    if (isOk(status) && config.auto_calibrate)
        status = autoCalibrate();

    if (isError(status))
    {
        PDL_LOGE("DRV2605 initialization failed: %s", statusName(status));
        return fail(status);
    }

    PDL_LOGI(
        "DRV2605 initialized: device ID=0x%02X, library=%u, actuator=%s",
        static_cast<unsigned int>(device_id),
        static_cast<unsigned int>(config.waveform_library),
        config.actuator == Drv2605Actuator::erm ? "ERM" : "LRA");
    return Status::ok;
}

Status Drv2605::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    const Status stop_status = stop();
    const Status transport_status = device_.deinitialize();
    if (isError(transport_status))
        return transport_status;

    initialized_ = false;
    PDL_LOGI("DRV2605 deinitialized");
    return stop_status;
}

bool Drv2605::isInitialized() const noexcept
{
    return initialized_;
}

Status Drv2605::readDeviceId(
    Drv2605DeviceId &device_id,
    std::uint32_t timeout_ms) const
{
    std::uint8_t status_register{};
    const Status status = readStatus(status_register, timeout_ms);
    if (isError(status))
        return status;

    const auto raw_id = static_cast<std::uint8_t>(
        (status_register & reg::status_device_id_mask) >>
        reg::status_device_id_shift);
    const Drv2605DeviceId value = static_cast<Drv2605DeviceId>(raw_id);
    device_id = isSupportedDevice(value) ? value : Drv2605DeviceId::unknown;
    return Status::ok;
}

Status Drv2605::readStatus(
    std::uint8_t &status,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status result = readRegister(reg::status, value, timeout_ms);
    if (isOk(result))
        status = value;
    return result;
}

Status Drv2605::setMode(Drv2605Mode mode, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (!isValidMode(mode))
        return Status::invalid_argument;

    return writeRegister(
        reg::mode,
        static_cast<std::uint8_t>(mode),
        timeout_ms);
}

Status Drv2605::readMode(
    Drv2605Mode &mode,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegister(reg::mode, value, timeout_ms);
    if (isError(status))
        return status;

    const auto decoded = static_cast<Drv2605Mode>(
        (value & 0x40U) != 0U ? 0x40U : value & 0x07U);
    if (!isValidMode(decoded))
        return Status::invalid_data;

    mode = decoded;
    return Status::ok;
}

Status Drv2605::setStandby(bool standby, std::uint32_t timeout_ms) const
{
    return setMode(
        standby ? Drv2605Mode::standby : Drv2605Mode::internal_trigger,
        timeout_ms);
}

Status Drv2605::setActuatorType(
    Drv2605Actuator actuator,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (actuator != Drv2605Actuator::erm &&
        actuator != Drv2605Actuator::lra)
    {
        return Status::invalid_argument;
    }

    Status status = updateRegisterBits(
        reg::feedback_control,
        reg::feedback_lra_mode,
        actuator == Drv2605Actuator::lra ? reg::feedback_lra_mode : 0U,
        timeout_ms);
    if (isError(status))
        return status;

    return selectWaveformLibrary(
        actuator == Drv2605Actuator::lra ? 6U : 1U,
        timeout_ms);
}

Status Drv2605::readActuatorType(
    Drv2605Actuator &actuator,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegister(reg::feedback_control, value, timeout_ms);
    if (isOk(status))
    {
        actuator = (value & reg::feedback_lra_mode) != 0U
                       ? Drv2605Actuator::lra
                       : Drv2605Actuator::erm;
    }
    return status;
}

Status Drv2605::selectWaveformLibrary(
    std::uint8_t library,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (library > reg::library_selection_mask)
        return Status::invalid_argument;

    return updateRegisterBits(
        reg::library,
        reg::library_selection_mask,
        library,
        timeout_ms);
}

Status Drv2605::setRatedVoltageRegister(
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : writeRegister(reg::rated_voltage, value, timeout_ms);
}

Status Drv2605::setOverdriveClampRegister(
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : writeRegister(reg::overdrive_clamp_voltage, value, timeout_ms);
}

Status Drv2605::setOpenLoop(
    bool enabled,
    Drv2605Actuator actuator,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (actuator != Drv2605Actuator::erm &&
        actuator != Drv2605Actuator::lra)
    {
        return Status::invalid_argument;
    }

    constexpr std::uint8_t mask =
        reg::control_3_rtp_open_loop | reg::control_3_lra_open_loop;
    const std::uint8_t value = !enabled
                                   ? 0U
                                   : actuator == Drv2605Actuator::erm
                                         ? reg::control_3_rtp_open_loop
                                         : reg::control_3_lra_open_loop;
    return updateRegisterBits(reg::control_3, mask, value, timeout_ms);
}

Status Drv2605::playEffect(
    std::uint8_t effect_id,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (effect_id < minimumEffectId || effect_id > maximumEffectId)
        return Status::invalid_argument;

    Status status = setMode(Drv2605Mode::internal_trigger, timeout_ms);
    if (isOk(status))
    {
        status = writeRegister(
            reg::waveform_sequence_1,
            effect_id,
            timeout_ms);
    }
    if (isOk(status))
    {
        status = writeRegister(
            static_cast<std::uint8_t>(reg::waveform_sequence_1 + 1U),
            0,
            timeout_ms);
    }
    if (isOk(status))
        status = writeRegister(reg::go, reg::go_bit, timeout_ms);
    return status;
}

Status Drv2605::setSequence(
    const std::uint8_t *effects,
    std::size_t effect_count,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if ((effects == nullptr && effect_count != 0U) ||
        effect_count > sequenceSlots)
    {
        return Status::invalid_argument;
    }
    for (std::size_t index = 0; index < effect_count; ++index)
    {
        if (effects[index] > maximumEffectId)
            return Status::invalid_argument;
    }

    for (std::size_t index = 0; index < sequenceSlots; ++index)
    {
        const std::uint8_t effect = index < effect_count ? effects[index] : 0U;
        const Status status = writeRegister(
            static_cast<std::uint8_t>(reg::waveform_sequence_1 + index),
            effect,
            timeout_ms);
        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Drv2605::clearSequence(std::uint32_t timeout_ms) const
{
    return setSequence(nullptr, 0, timeout_ms);
}

Status Drv2605::playSequence(std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    Status status = setMode(Drv2605Mode::internal_trigger, timeout_ms);
    if (isOk(status))
        status = writeRegister(reg::go, reg::go_bit, timeout_ms);
    return status;
}

Status Drv2605::stop(std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : writeRegister(reg::go, 0, timeout_ms);
}

Status Drv2605::isPlaying(
    bool &playing,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegister(reg::go, value, timeout_ms);
    if (isOk(status))
        playing = (value & reg::go_bit) != 0U;
    return status;
}

Status Drv2605::setRealtimeValue(
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    Status status = setMode(Drv2605Mode::real_time_playback, timeout_ms);
    if (isOk(status))
        status = writeRegister(reg::realtime_input, value, timeout_ms);
    return status;
}

Status Drv2605::readRealtimeValue(
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t raw{};
    const Status status = readRegister(reg::realtime_input, raw, timeout_ms);
    if (isOk(status))
        value = raw;
    return status;
}

Status Drv2605::autoCalibrate(
    std::uint32_t calibration_timeout_ms,
    std::uint32_t transaction_timeout_ms) const
{
    return runAutoCalibration(
        nullptr,
        calibration_timeout_ms,
        transaction_timeout_ms);
}

Status Drv2605::autoCalibrate(
    Drv2605CalibrationResult &result,
    std::uint32_t calibration_timeout_ms,
    std::uint32_t transaction_timeout_ms) const
{
    return runAutoCalibration(
        &result,
        calibration_timeout_ms,
        transaction_timeout_ms);
}

Status Drv2605::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status Drv2605::readRegister(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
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

Status Drv2605::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Drv2605::updateRegisterBits(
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

Status Drv2605::runAutoCalibration(
    Drv2605CalibrationResult *result,
    std::uint32_t calibration_timeout_ms,
    std::uint32_t transaction_timeout_ms) const
{
    const Status ready = checkReady(transaction_timeout_ms);
    if (isError(ready))
        return ready;
    if (calibration_timeout_ms == 0U)
        return Status::invalid_argument;

    Status operation_status = setMode(
        Drv2605Mode::auto_calibration,
        transaction_timeout_ms);
    if (isOk(operation_status))
    {
        operation_status = writeRegister(
            reg::go,
            reg::go_bit,
            transaction_timeout_ms);
    }

    bool playing = true;
    std::uint32_t elapsed_ms = 0;
    while (isOk(operation_status) && playing)
    {
        operation_status = isPlaying(playing, transaction_timeout_ms);
        if (isError(operation_status) || !playing)
            break;
        if (elapsed_ms >= calibration_timeout_ms)
        {
            operation_status = Status::timeout;
            break;
        }

        const std::uint32_t remaining_ms =
            calibration_timeout_ms - elapsed_ms;
        const std::uint32_t delay_ms = remaining_ms < 10U ? remaining_ms : 10U;
        delayMilliseconds(delay_ms);
        elapsed_ms += delay_ms;
    }

    Drv2605CalibrationResult value{};
    std::uint8_t status_register{};
    if (isOk(operation_status))
        operation_status = readStatus(status_register, transaction_timeout_ms);
    if (isOk(operation_status))
    {
        operation_status = readRegister(
            reg::auto_calibration_compensation,
            value.compensation,
            transaction_timeout_ms);
    }
    if (isOk(operation_status))
    {
        operation_status = readRegister(
            reg::auto_calibration_back_emf,
            value.back_emf,
            transaction_timeout_ms);
    }
    if (isOk(operation_status))
    {
        operation_status = readRegister(
            reg::feedback_control,
            value.feedback_control,
            transaction_timeout_ms);
    }
    if (isOk(operation_status))
    {
        value.diagnostic_failed =
            (status_register & reg::status_diagnostic_result) != 0U;
        if (result != nullptr)
            *result = value;
        if (value.diagnostic_failed)
            operation_status = Status::invalid_data;
    }

    if (operation_status == Status::timeout)
        (void)stop(transaction_timeout_ms);
    const Status restore_status = setMode(
        Drv2605Mode::internal_trigger,
        transaction_timeout_ms);
    if (isOk(operation_status) && isError(restore_status))
        operation_status = restore_status;

    if (isError(operation_status))
    {
        PDL_LOGE(
            "DRV2605 auto calibration failed: %s",
            statusName(operation_status));
    }
    else
    {
        PDL_LOGI(
            "DRV2605 auto calibration complete: compensation=0x%02X, back EMF=0x%02X",
            static_cast<unsigned int>(value.compensation),
            static_cast<unsigned int>(value.back_emf));
    }
    return operation_status;
}
}
