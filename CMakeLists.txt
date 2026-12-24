set(PDL_SRCS
    "src/core/log.cpp"
    "port/esp_idf/src/i2c_bus.cpp"
    "port/esp_idf/src/i2c_device.cpp"
    "port/esp_idf/src/spi_bus.cpp"
    "port/esp_idf/src/spi_device.cpp"
    "port/esp_idf/src/gpio_interrupt.cpp"
    "port/esp_idf/src/task_delay.cpp"
    "port/esp_idf/src/uart_device.cpp"
)

if(CONFIG_PDL_DRIVER_ADC_ADS1115)
    list(APPEND PDL_SRCS "src/drivers/adc/ads1115/ads1115.cpp")
endif()

if(CONFIG_PDL_DRIVER_AUDIO_ES7210)
    list(APPEND PDL_SRCS "src/drivers/audio/es7210/es7210.cpp")
endif()

if(CONFIG_PDL_DRIVER_AUDIO_ES8311)
    list(APPEND PDL_SRCS "src/drivers/audio/es8311/es8311.cpp")
endif()

if(CONFIG_PDL_DRIVER_AUDIO_ES8389)
    list(APPEND PDL_SRCS "src/drivers/audio/es8389/es8389.cpp")
endif()

if(CONFIG_PDL_DRIVER_CAMERA_OV2710)
    list(APPEND PDL_SRCS "src/drivers/camera/ov2710/ov2710.cpp")
endif()

if(CONFIG_PDL_DRIVER_CHARGE_AXP517)
    list(APPEND PDL_SRCS "src/drivers/charge/axp517/axp517.cpp")
endif()

if(CONFIG_PDL_DRIVER_CHARGE_TG29)
    list(APPEND PDL_SRCS "src/drivers/charge/tg29/tg29.cpp")
endif()

if(CONFIG_PDL_DRIVER_DISPLAY_CO5300)
    list(APPEND PDL_SRCS
        "src/drivers/display/co5300/co5300.cpp"
        "src/drivers/display/co5300/co5300_init_commands.cpp"
    )
endif()

if(CONFIG_PDL_DRIVER_DISPLAY_JD9365 AND CONFIG_SOC_MIPI_DSI_SUPPORTED)
    list(APPEND PDL_SRCS
        "src/drivers/display/jd9365/jd9365.cpp"
        "src/drivers/display/jd9365/jd9365_commands.cpp"
        "src/drivers/display/jd9365/jd9365_init_commands.cpp"
    )
endif()

if(CONFIG_PDL_DRIVER_DISPLAY_JD9365DA AND CONFIG_SOC_MIPI_DSI_SUPPORTED)
    list(APPEND PDL_SRCS
        "src/drivers/display/jd9365da/jd9365da.cpp"
        "src/drivers/display/jd9365da/jd9365da_init_commands.cpp"
    )
endif()

if(CONFIG_PDL_DRIVER_DISPLAY_ILI9882 AND CONFIG_SOC_MIPI_DSI_SUPPORTED)
    list(APPEND PDL_SRCS
        "src/drivers/display/ili9882/ili9882.cpp"
        "src/drivers/display/ili9882/ili9882_init_commands.cpp"
    )
endif()

if(CONFIG_PDL_DRIVER_DISPLAY_ST7796 AND CONFIG_SOC_MIPI_DSI_SUPPORTED)
    list(APPEND PDL_SRCS
        "src/drivers/display/st7796/st7796.cpp"
        "src/drivers/display/st7796/st7796_init_commands.cpp"
    )
endif()

if(CONFIG_PDL_DRIVER_ETH_IP101)
    list(APPEND PDL_SRCS "src/drivers/eth/ip101/ip101.cpp")
endif()

if(CONFIG_PDL_DRIVER_EXPAND_IO_XL9555)
    list(APPEND PDL_SRCS "src/drivers/expand_io/xl9555/xl9555.cpp")
endif()

if(CONFIG_PDL_DRIVER_GPS_L76K)
    list(APPEND PDL_SRCS "src/drivers/gps/l76k/l76k.cpp")
endif()

if(CONFIG_PDL_DRIVER_KEYPAD_SCAN_TCA8418)
    list(APPEND PDL_SRCS "src/drivers/keypad_scan/tca8418/tca8418.cpp")
endif()

if(CONFIG_PDL_DRIVER_LED_AW21009)
    list(APPEND PDL_SRCS "src/drivers/led/aw21009/aw21009.cpp")
endif()

if(CONFIG_PDL_DRIVER_LED_WS2812)
    list(APPEND PDL_SRCS "src/drivers/led/ws2812/ws2812.cpp")
    if(CONFIG_SOC_RMT_SUPPORTED)
        list(APPEND PDL_SRCS "port/esp_idf/src/ws2812_rmt.cpp")
    endif()
endif()

if(CONFIG_PDL_DRIVER_MOTOR_DRV2605)
    list(APPEND PDL_SRCS "src/drivers/motor/drv2605/drv2605.cpp")
endif()

if(CONFIG_PDL_DRIVER_MOTOR_AW86224)
    list(APPEND PDL_SRCS "src/drivers/motor/aw86224/aw86224.cpp")
endif()

if(CONFIG_PDL_DRIVER_POWER_SGM38121)
    list(APPEND PDL_SRCS "src/drivers/power/sgm38121/sgm38121.cpp")
endif()

if(CONFIG_PDL_DRIVER_SENSOR_QMI8658C)
    list(APPEND PDL_SRCS "src/drivers/sensor/qmi8658c/qmi8658c.cpp")
endif()

if(CONFIG_PDL_DRIVER_SENSOR_QMC6309)
    list(APPEND PDL_SRCS "src/drivers/sensor/qmc6309/qmc6309.cpp")
endif()

if(CONFIG_PDL_DRIVER_SENSOR_BME280)
    list(APPEND PDL_SRCS "src/drivers/sensor/bme280/bme280.cpp")
endif()

if(CONFIG_PDL_DRIVER_TOUCH_JADARD)
    list(APPEND PDL_SRCS "src/drivers/touch/jadard/jadard.cpp")
endif()

if(CONFIG_PDL_DRIVER_TOUCH_GT911)
    list(APPEND PDL_SRCS "src/drivers/touch/gt911/gt911.cpp")
endif()

if(CONFIG_PDL_DRIVER_TOUCH_HYN_CHIP)
    list(APPEND PDL_SRCS "src/drivers/touch/hyn_chip/hyn_chip.cpp")
endif()

if(CONFIG_PDL_DRIVER_TOUCH_ILI9882)
    list(APPEND PDL_SRCS "src/drivers/touch/ili9882/ili9882.cpp")
endif()

set(PDL_REQUIRES
    esp_driver_gpio
    esp_driver_i2c
    esp_driver_spi
    esp_driver_rmt
    esp_driver_uart
    # The public IP101 header exposes ESP-IDF Ethernet PHY types. Keep this
    # requirement unconditional so IDF's early dependency pass also exports
    # the include directory to downstream components.
    esp_eth
    freertos
    # The public display headers (co5300.hpp, etc.) include esp_lcd headers.
    # Keep the requirement unconditional: IDF evaluates component CMakeLists
    # once in a requirements pass BEFORE sdkconfig is loaded, so CONFIG_*
    # conditionals are undefined there and a conditional REQUIRE would be
    # dropped from the dependency graph.
    esp_lcd
    esp_hw_support
)

if(CONFIG_PDL_DRIVER_ETH_IP101 AND
   DEFINED IDF_VERSION_MAJOR AND
   IDF_VERSION_MAJOR GREATER_EQUAL 6)
    list(APPEND PDL_REQUIRES espressif__ip101)
endif()

idf_component_register(
    SRCS ${PDL_SRCS}
    INCLUDE_DIRS
        "include"
        "port/esp_idf/include"
    REQUIRES ${PDL_REQUIRES}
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
