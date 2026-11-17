#pragma once

#include <cstdint>

#include <driver/gpio.h>
#include <esp_err.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_dev.h>
#include <esp_lcd_panel_io.h>

#include <pdl/drivers/display/st7796/st7796_init_commands.hpp>

namespace pdl::display
{
struct St7796Config
{
    esp_lcd_dsi_bus_handle_t dsi_bus{};
    const esp_lcd_dpi_panel_config_t *dpi_config{};
    St7796InitSequence init_sequence{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    // Module MADCTL entries retain orientation, but use this RGB/BGR bit.
    lcd_rgb_element_order_t color_order{LCD_RGB_ELEMENT_ORDER_RGB};
    // Authoritative COLMOD, including entries in the module command table.
    // Must match the DPI output format: 16 (RGB565), 18 (RGB666), 24 (RGB888).
    std::uint8_t bits_per_pixel{24};
    bool reset_active_high{};
};

// ESP-IDF MIPI-DSI framework wrapper. IO and DSI bus remain caller-owned.
// A nonempty module sequence is required; its storage must outlive the panel.
// GPIO_NUM_NC uses DCS software reset; otherwise the wrapper configures and
// releases the supplied reset GPIO. BSP owns power, PHY LDO and backlight.
// Output remains unchanged on failure. Reset must precede initialization;
// repeated init/reset after successful init returns ESP_ERR_INVALID_STATE.
// Use standard esp_lcd_panel_* operations and delete the panel before IO/bus.
[[nodiscard]] esp_err_t newSt7796Panel(
    esp_lcd_panel_io_handle_t io,
    const St7796Config &config,
    esp_lcd_panel_handle_t *out_panel);
}
