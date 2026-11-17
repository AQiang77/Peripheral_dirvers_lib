#include <pdl/ports/esp_idf/gpio_interrupt.hpp>

#include <esp_err.h>

#include <pdl/core/log.hpp>

namespace
{
pdl::Status toStatus(esp_err_t error) noexcept
{
    switch (error)
    {
    case ESP_OK:
        return pdl::Status::ok;
    case ESP_ERR_INVALID_ARG:
        return pdl::Status::invalid_argument;
    case ESP_ERR_INVALID_STATE:
        return pdl::Status::busy;
    case ESP_ERR_NO_MEM:
        return pdl::Status::no_memory;
    case ESP_ERR_NOT_FOUND:
        return pdl::Status::device_not_found;
    default:
        return pdl::Status::io_error;
    }
}

bool isValidTrigger(gpio_int_type_t trigger) noexcept
{
    return trigger == GPIO_INTR_POSEDGE ||
           trigger == GPIO_INTR_NEGEDGE ||
           trigger == GPIO_INTR_ANYEDGE ||
           trigger == GPIO_INTR_LOW_LEVEL ||
           trigger == GPIO_INTR_HIGH_LEVEL;
}
}

namespace pdl::esp_idf
{
GpioInterrupt::~GpioInterrupt()
{
    release();
}

Status GpioInterrupt::initialize(
    const Config &config,
    IsrHandler handler,
    void *argument)
{
    if (isInitialized())
        return Status::already_initialized;
    if (!GPIO_IS_VALID_GPIO(config.gpio) || handler == nullptr ||
        !isValidTrigger(config.trigger) ||
        (config.enable_internal_pullup && config.enable_internal_pulldown))
    {
        return Status::invalid_argument;
    }

    gpio_config_t gpio_configuration{};
    gpio_configuration.pin_bit_mask = std::uint64_t{1} << config.gpio;
    gpio_configuration.mode = GPIO_MODE_INPUT;
    gpio_configuration.pull_up_en = config.enable_internal_pullup
                                        ? GPIO_PULLUP_ENABLE
                                        : GPIO_PULLUP_DISABLE;
    gpio_configuration.pull_down_en = config.enable_internal_pulldown
                                          ? GPIO_PULLDOWN_ENABLE
                                          : GPIO_PULLDOWN_DISABLE;
    gpio_configuration.intr_type = config.trigger;

    esp_err_t error = gpio_config(&gpio_configuration);
    if (error != ESP_OK)
        return toStatus(error);

    error = gpio_install_isr_service(config.isr_service_flags);
    if (error != ESP_OK && error != ESP_ERR_INVALID_STATE)
    {
        gpio_reset_pin(config.gpio);
        return toStatus(error);
    }

    error = gpio_isr_handler_add(config.gpio, handler, argument);
    if (error != ESP_OK)
    {
        gpio_reset_pin(config.gpio);
        return toStatus(error);
    }

    gpio_ = config.gpio;
    PDL_LOGI(
        "GPIO interrupt initialized: GPIO%d, trigger=%d",
        static_cast<int>(gpio_),
        static_cast<int>(config.trigger));
    return Status::ok;
}

Status GpioInterrupt::deinitialize()
{
    if (!isInitialized())
        return Status::not_initialized;

    const gpio_num_t gpio = gpio_;
    const esp_err_t disable_error = gpio_intr_disable(gpio);
    const esp_err_t remove_error = gpio_isr_handler_remove(gpio);
    const esp_err_t reset_error = gpio_reset_pin(gpio);
    gpio_ = GPIO_NUM_NC;

    if (disable_error != ESP_OK)
        return toStatus(disable_error);
    if (remove_error != ESP_OK)
        return toStatus(remove_error);
    return toStatus(reset_error);
}

Status GpioInterrupt::setTrigger(gpio_int_type_t trigger)
{
    if (!isInitialized())
        return Status::not_initialized;
    if (!isValidTrigger(trigger))
        return Status::invalid_argument;
    return toStatus(gpio_set_intr_type(gpio_, trigger));
}

Status GpioInterrupt::enable()
{
    if (!isInitialized())
        return Status::not_initialized;
    return toStatus(gpio_intr_enable(gpio_));
}

Status GpioInterrupt::disable()
{
    if (!isInitialized())
        return Status::not_initialized;
    return toStatus(gpio_intr_disable(gpio_));
}

Status GpioInterrupt::readLevel(bool &high) const
{
    if (!isInitialized())
        return Status::not_initialized;

    high = gpio_get_level(gpio_) != 0;
    return Status::ok;
}

bool GpioInterrupt::isInitialized() const noexcept
{
    return gpio_ != GPIO_NUM_NC;
}

gpio_num_t GpioInterrupt::gpio() const noexcept
{
    return gpio_;
}

void GpioInterrupt::release() noexcept
{
    if (!isInitialized())
        return;

    gpio_intr_disable(gpio_);
    gpio_isr_handler_remove(gpio_);
    gpio_reset_pin(gpio_);
    gpio_ = GPIO_NUM_NC;
}
}
