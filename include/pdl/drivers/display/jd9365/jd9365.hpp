#pragma once

#include <cstdint>

#include <driver/gpio.h>
#include <esp_err.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_dev.h>
#include <esp_lcd_panel_io.h>

#include <pdl/drivers/display/jd9365/jd9365_init_commands.hpp>

namespace pdl::display
{
struct Jd9365Config
{
    esp_lcd_dsi_bus_handle_t dsi_bus{};
    const esp_lcd_dpi_panel_config_t *dpi_config{};
    Jd9365InitSequence init_sequence{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    lcd_rgb_element_order_t color_order{LCD_RGB_ELEMENT_ORDER_RGB};
    std::uint8_t lane_count{2};
    // Authoritative panel COLMOD; user-page COLMOD entries use this depth.
    std::uint8_t bits_per_pixel{24};
    bool reset_active_high{};
    bool read_display_id{true};
};

// io and dsi_bus remain owned by the caller. The returned panel owns only its
// DPI panel and reset GPIO configuration. Command data must remain valid until
// esp_lcd_panel_init() returns.
[[nodiscard]] esp_err_t newJd9365Panel(
    esp_lcd_panel_io_handle_t io,
    const Jd9365Config &config,
    esp_lcd_panel_handle_t *out_panel);

// Suspend/resume the DPI stream without reading any panel registers. The
// resume path rewrites the JD9365 command configuration and restarts the
// already-created DPI DMA descriptors from framebuffer zero.
[[nodiscard]] esp_err_t suspendJd9365Panel(esp_lcd_panel_handle_t panel);
[[nodiscard]] esp_err_t resumeJd9365Panel(esp_lcd_panel_handle_t panel);
}
