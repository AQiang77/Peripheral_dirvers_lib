#include <pdl/drivers/expand_io/xl9555.hpp>

#include <pdl/core/log.hpp>

namespace
{
    constexpr std::uint8_t kInputPort0 = 0x00;
    constexpr std::uint8_t kOutputPort0 = 0x02;
    constexpr std::uint8_t kPolarityPort0 = 0x04;
    constexpr std::uint8_t kConfigurationPort0 = 0x06;

    static_assert(pdl::expand_io::Xl9555::pinCount == 16);

    constexpr bool isValidPin(std::uint8_t pin) noexcept
    {
        return pin < pdl::expand_io::Xl9555::pinCount;
    }

    constexpr std::uint16_t pinMask(std::uint8_t pin) noexcept
    {
        return static_cast<std::uint16_t>(std::uint16_t{1} << pin);
    }
}

namespace pdl::expand_io
{
    Xl9555::Xl9555(I2cDevice &device) noexcept
        : device_(device)
    {
    }

    Status Xl9555::initialize()
    {
        if (initialized_)
        {
            PDL_LOGW("XL9555 is already initialized");
            return Status::already_initialized;
        }

        Status status = device_.initialize();
        if (isError(status))
        {
            PDL_LOGE("Failed to initialize XL9555 transport: %s", statusName(status));
            return status;
        }

        std::uint16_t input_mask{};
        std::uint16_t output_latches{};
        std::uint16_t polarity_mask{};
        std::uint16_t input_levels{};

        status = readRegisterPair(kConfigurationPort0, input_mask, 100);
        if (isOk(status))
            status = readRegisterPair(kOutputPort0, output_latches, 100);
        if (isOk(status))
            status = readRegisterPair(kPolarityPort0, polarity_mask, 100);
        if (isOk(status))
            status = readRegisterPair(kInputPort0, input_levels, 100);

        if (isError(status))
        {
            PDL_LOGE("Failed to read XL9555 registers: %s", statusName(status));
            const Status deinitialize_status = device_.deinitialize();
            if (isError(deinitialize_status))
            {
                PDL_LOGE(
                    "Failed to deinitialize XL9555 transport: %s",
                    statusName(deinitialize_status));
            }
            return status;
        }

        input_mask_ = input_mask;
        output_latches_ = output_latches;
        polarity_inversion_mask_ = polarity_mask;
        last_input_levels_ = input_levels;
        interrupt_mask_ = 0;
        initialized_ = true;
        PDL_LOGI("XL9555 initialized");
        return Status::ok;
    }

    Status Xl9555::deinitialize()
    {
        if (!initialized_)
            return Status::not_initialized;

        const Status status = device_.deinitialize();
        if (isOk(status))
        {
            initialized_ = false;
            interrupt_mask_ = 0;
            PDL_LOGI("XL9555 deinitialized");
        }
        else
        {
            PDL_LOGE("Failed to deinitialize XL9555: %s", statusName(status));
        }
        return status;
    }

    bool Xl9555::isInitialized() const noexcept
    {
        return initialized_;
    }

    Status Xl9555::setPinMode(std::uint8_t pin, Xl9555PinMode mode, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (!isValidPin(pin))
            return Status::invalid_argument;
        if (mode != Xl9555PinMode::input && mode != Xl9555PinMode::output)
            return Status::invalid_argument;

        const std::uint16_t mask = pinMask(pin);
        const std::uint16_t updated = mode == Xl9555PinMode::input
                                          ? static_cast<std::uint16_t>(input_mask_ | mask)
                                          : static_cast<std::uint16_t>(input_mask_ & ~mask);
        return setPinModes(updated, timeout_ms);
    }

    Status Xl9555::setPinModes(std::uint16_t input_mask, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        if (input_mask == input_mask_)
            return Status::ok;

        const Status status = writeRegisterPair(
            kConfigurationPort0, input_mask, timeout_ms);
        if (isOk(status))
        {
            input_mask_ = input_mask;
            interrupt_mask_ &= input_mask_;
        }
        return status;
    }

    Status Xl9555::setAllPinModes(Xl9555PinMode mode, std::uint32_t timeout_ms)
    {
        if (mode != Xl9555PinMode::input && mode != Xl9555PinMode::output)
            return Status::invalid_argument;

        return setPinModes(
            mode == Xl9555PinMode::input ? allPins : std::uint16_t{0},
            timeout_ms);
    }

    std::uint16_t Xl9555::inputMask() const noexcept
    {
        return input_mask_;
    }

    Status Xl9555::readPin(std::uint8_t pin, bool &high, std::uint32_t timeout_ms)
    {
        if (!isValidPin(pin))
            return Status::invalid_argument;

        std::uint16_t levels{};
        const Status status = readInputs(levels, timeout_ms);
        if (isOk(status))
            high = (levels & pinMask(pin)) != 0U;
        return status;
    }

    Status Xl9555::readInputs(std::uint16_t &levels, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t value{};
        const Status status = readRegisterPair(kInputPort0, value, timeout_ms);
        if (isOk(status))
        {
            levels = value;
            last_input_levels_ = value;
        }
        return status;
    }

    Status Xl9555::writePin(std::uint8_t pin, bool high, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (!isValidPin(pin))
            return Status::invalid_argument;

        const std::uint16_t mask = pinMask(pin);
        const std::uint16_t updated = high
                                          ? static_cast<std::uint16_t>(output_latches_ | mask)
                                          : static_cast<std::uint16_t>(output_latches_ & ~mask);
        return writeOutputs(updated, timeout_ms);
    }

    Status Xl9555::writeOutputs(std::uint16_t levels, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        if (levels == output_latches_)
            return Status::ok;

        const Status status = writeRegisterPair(kOutputPort0, levels, timeout_ms);
        if (isOk(status))
            output_latches_ = levels;
        return status;
    }

    Status Xl9555::writeAllOutputs(bool high, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        const std::uint16_t output_mask = static_cast<std::uint16_t>(~input_mask_);
        const std::uint16_t levels = high
                                         ? static_cast<std::uint16_t>(
                                               output_latches_ | output_mask)
                                         : static_cast<std::uint16_t>(
                                               output_latches_ & ~output_mask);
        return writeOutputs(levels, timeout_ms);
    }

    std::uint16_t Xl9555::outputLatches() const noexcept
    {
        return output_latches_;
    }

    Status Xl9555::setPinPolarityInverted(std::uint8_t pin, bool inverted, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if (!isValidPin(pin))
            return Status::invalid_argument;

        const std::uint16_t mask = pinMask(pin);
        const std::uint16_t updated = inverted
                                          ? static_cast<std::uint16_t>(
                                                polarity_inversion_mask_ | mask)
                                          : static_cast<std::uint16_t>(
                                                polarity_inversion_mask_ & ~mask);
        return setPolarityInversion(updated, timeout_ms);
    }

    Status Xl9555::setPolarityInversion(std::uint16_t inverted_mask, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        if (inverted_mask == polarity_inversion_mask_)
            return Status::ok;

        const Status status = writeRegisterPair(
            kPolarityPort0, inverted_mask, timeout_ms);
        if (isOk(status))
            polarity_inversion_mask_ = inverted_mask;
        return status;
    }

    std::uint16_t Xl9555::polarityInversionMask() const noexcept
    {
        return polarity_inversion_mask_;
    }

    Status Xl9555::configureInterrupts(std::uint16_t input_pin_mask, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;
        if ((input_pin_mask & static_cast<std::uint16_t>(~input_mask_)) != 0U)
            return Status::invalid_argument;

        std::uint16_t levels{};
        const Status status = readRegisterPair(kInputPort0, levels, timeout_ms);
        if (isOk(status))
        {
            interrupt_mask_ = input_pin_mask;
            last_input_levels_ = levels;
        }
        return status;
    }

    std::uint16_t Xl9555::interruptMask() const noexcept
    {
        return interrupt_mask_;
    }

    Status Xl9555::readInterruptStatus(std::uint16_t &changed_pins, std::uint16_t &levels, std::uint32_t timeout_ms)
    {
        const Status ready = checkReady(timeout_ms);
        if (isError(ready))
            return ready;

        std::uint16_t current_levels{};
        const Status status = readRegisterPair(
            kInputPort0, current_levels, timeout_ms);
        if (isError(status))
            return status;

        changed_pins = static_cast<std::uint16_t>(
            (current_levels ^ last_input_levels_) & interrupt_mask_);
        levels = current_levels;
        last_input_levels_ = current_levels;
        return Status::ok;
    }

    Status Xl9555::checkReady(std::uint32_t timeout_ms) const noexcept
    {
        if (!initialized_)
            return Status::not_initialized;
        if (timeout_ms == 0U)
            return Status::invalid_argument;
        return Status::ok;
    }

    Status Xl9555::readRegisterPair(std::uint8_t first_register, std::uint16_t &value, std::uint32_t timeout_ms) const
    {
        std::uint8_t data[2]{};
        const Status status = device_.writeRead(
            &first_register,
            sizeof(first_register),
            data,
            sizeof(data),
            timeout_ms);
        if (isOk(status))
        {
            value = static_cast<std::uint16_t>(data[0]) |
                    static_cast<std::uint16_t>(
                        static_cast<std::uint16_t>(data[1]) << 8U);
        }
        return status;
    }

    Status Xl9555::writeRegisterPair(std::uint8_t first_register, std::uint16_t value, std::uint32_t timeout_ms) const
    {
        const std::uint8_t data[]{
            first_register,
            static_cast<std::uint8_t>(value & 0xFFU),
            static_cast<std::uint8_t>(value >> 8U),
        };
        return device_.write(data, sizeof(data), timeout_ms);
    }
}
