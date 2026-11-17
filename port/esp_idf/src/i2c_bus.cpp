#include <pdl/ports/esp_idf/i2c_bus.hpp>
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
        return pdl::Status::busy;
    default:
        return pdl::Status::io_error;
    }
}
}

namespace pdl::esp_idf
{
I2cBus::~I2cBus()
{
    if (handle_ != nullptr)
        i2c_del_master_bus(handle_);
}

Status I2cBus::initialize(gpio_num_t sda, gpio_num_t scl)
{
    Config config{};
    config.sda = sda;
    config.scl = scl;
    return initialize(config);
}

Status I2cBus::initialize(const Config &config)
{
    if (handle_ != nullptr)
    {
        PDL_LOGW("Cannot initialize I2C bus: already initialized");
        return Status::already_initialized;
    }
    if (config.sda == GPIO_NUM_NC || config.scl == GPIO_NUM_NC ||
        config.sda == config.scl)
    {
        PDL_LOGW("Cannot initialize I2C bus: invalid SDA/SCL pins");
        return Status::invalid_argument;
    }

    PDL_LOGI(
        "Initializing I2C bus: port=%d, SDA=%d, SCL=%d",
        static_cast<int>(config.port),
        static_cast<int>(config.sda),
        static_cast<int>(config.scl));

    i2c_master_bus_config_t bus_config{};
    bus_config.i2c_port = config.port;
    bus_config.sda_io_num = config.sda;
    bus_config.scl_io_num = config.scl;
    bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_config.glitch_ignore_cnt = config.glitch_ignore_count;
    bus_config.flags.enable_internal_pullup = config.enable_internal_pullup;

    const Status status = toStatus(i2c_new_master_bus(&bus_config, &handle_));
    if (isOk(status))
        PDL_LOGI("I2C bus initialized");
    else
        PDL_LOGE("I2C bus initialization failed: %s", statusName(status));
    return status;
}

Status I2cBus::deinitialize()
{
    if (handle_ == nullptr)
    {
        PDL_LOGW("Cannot deinitialize I2C bus: not initialized");
        return Status::not_initialized;
    }

    const esp_err_t error = i2c_del_master_bus(handle_);
    if (error == ESP_OK)
        handle_ = nullptr;
    const Status status = toStatus(error);
    if (isOk(status))
        PDL_LOGI("I2C bus deinitialized");
    else
        PDL_LOGE("I2C bus deinitialization failed: %s", statusName(status));
    return status;
}

Status I2cBus::reset()
{
    if (handle_ == nullptr)
        return Status::not_initialized;
    const Status status = toStatus(i2c_master_bus_reset(handle_));
    if (isOk(status))
        PDL_LOGI("I2C bus controller reset");
    else
        PDL_LOGE("I2C bus controller reset failed: %s", statusName(status));
    return status;
}

bool I2cBus::isInitialized() const noexcept
{
    return handle_ != nullptr;
}

i2c_master_bus_handle_t I2cBus::nativeHandle() const noexcept
{
    return handle_;
}
}
