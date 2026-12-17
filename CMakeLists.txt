set(PDL_SRCS
    "src/core/log.cpp"
    "src/drivers/audio/es7210/es7210.cpp"
    "src/drivers/audio/es8311/es8311.cpp"
    "src/drivers/audio/es8389/es8389.cpp"
    "src/drivers/camera/ov2710/ov2710.cpp"
    "src/drivers/charge/axp517/axp517.cpp"
    "src/drivers/charge/tg29/tg29.cpp"
    "src/drivers/expand_io/xl9555/xl9555.cpp"
    "src/drivers/eth/ip101/ip101.cpp"
    "src/drivers/gps/l76k/l76k.cpp"
    "src/drivers/motor/drv2605/drv2605.cpp"
    "src/drivers/power/sgm38121/sgm38121.cpp"
    "src/drivers/sensor/qmi8658c/qmi8658c.cpp"
    "src/drivers/sensor/qmc6309/qmc6309.cpp"
    "src/drivers/touch/jadard/jadard.cpp"
    "src/drivers/touch/gt911/gt911.cpp"
    "src/drivers/touch/hyn_chip/hyn_chip.cpp"
    "src/drivers/touch/ili9882/ili9882.cpp"
    "src/drivers/display/co5300/co5300.cpp"
    "src/drivers/display/co5300/co5300_init_commands.cpp"
    "port/esp_idf/src/i2c_bus.cpp"
    "port/esp_idf/src/i2c_device.cpp"
    "port/esp_idf/src/spi_bus.cpp"
    "port/esp_idf/src/spi_device.cpp"
    "port/esp_idf/src/gpio_interrupt.cpp"
    "port/esp_idf/src/task_delay.cpp"
    "port/esp_idf/src/uart_device.cpp"
)

if(CONFIG_SOC_MIPI_DSI_SUPPORTED)
    list(APPEND PDL_SRCS
        "src/drivers/display/jd9365/jd9365.cpp"
        "src/drivers/display/jd9365/jd9365_commands.cpp"
        "src/drivers/display/jd9365/jd9365_init_commands.cpp"
        "src/drivers/display/jd9365da/jd9365da.cpp"
        "src/drivers/display/jd9365da/jd9365da_init_commands.cpp"
        "src/drivers/display/ili9882/ili9882.cpp"
        "src/drivers/display/ili9882/ili9882_init_commands.cpp"
        "src/drivers/display/st7796/st7796.cpp"
        "src/drivers/display/st7796/st7796_init_commands.cpp"
    )
endif()

idf_component_register(
    SRCS ${PDL_SRCS}
    INCLUDE_DIRS
        "include"
        "port/esp_idf/include"
    REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_spi
        esp_driver_uart
        esp_hw_support
        esp_eth
        esp_lcd
        freertos
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)

set(PDL_LOG_ENABLED_VALUE 0)
set(PDL_LOG_LEVEL_VALUE 0)

if(CONFIG_PDL_LOG_ENABLE)
    set(PDL_LOG_ENABLED_VALUE 1)
    set(PDL_LOG_LEVEL_VALUE 3)

    if(CONFIG_PDL_LOG_LEVEL_ERROR)
        set(PDL_LOG_LEVEL_VALUE 1)
    elseif(CONFIG_PDL_LOG_LEVEL_WARNING)
        set(PDL_LOG_LEVEL_VALUE 2)
    elseif(CONFIG_PDL_LOG_LEVEL_DEBUG)
        set(PDL_LOG_LEVEL_VALUE 4)
    endif()
endif()

target_compile_definitions(${COMPONENT_LIB} PUBLIC
    PDL_LOG_ENABLED=${PDL_LOG_ENABLED_VALUE}
    PDL_LOG_LEVEL=${PDL_LOG_LEVEL_VALUE}
)
