#pragma once

#include <cstdint>

#include <driver/gpio.h>
#include <esp_err.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_dev.h>
#include <esp_lcd_panel_io.h>

#include <pdl/drivers/display/jd9365da/jd9365da_init_commands.hpp>

namespace pdl::display
{
struct Jd9365daConfig
{
    esp_lcd_dsi_bus_handle_t dsi_bus{};
    const esp_lcd_dpi_panel_config_t *dpi_config{};
    Jd9365daInitSequence init_sequence{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    lcd_rgb_element_order_t color_order{LCD_RGB_ELEMENT_ORDER_RGB};
    std::uint8_t lane_count{2};
    // Authoritative panel COLMOD; user-page COLMOD entries use this depth.
    std::uint8_t bits_per_pixel{16};
    bool reset_active_high{};
    bool read_display_id{true};
};

// ESP-IDF framework wrapper. The caller owns IO and the DSI bus, and must
// supply a nonempty module initialization sequence. Command storage must
// outlive the panel (including subsequent esp_lcd_panel_init() calls).
// The output remains unchanged on failure. GPIO_NUM_NC leaves reset to BSP.
[[nodiscard]] esp_err_t newJd9365daPanel(
    esp_lcd_panel_io_handle_t io,
    const Jd9365daConfig &config,
    esp_lcd_panel_handle_t *out_panel);
}
