#pragma once

#include <cstdint>

#include <driver/gpio.h>
#include <esp_err.h>
#include <esp_lcd_panel_dev.h>
#include <esp_lcd_panel_io.h>

#include <pdl/drivers/display/co5300/co5300_init_commands.hpp>

namespace pdl::display
{
struct Co5300Config
{
    Co5300InitSequence init_sequence{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    lcd_rgb_element_order_t color_order{LCD_RGB_ELEMENT_ORDER_RGB};
    // Supported panel input formats are RGB565 (16) and RGB666 (18).
    // RGB666 transfers use three bytes per pixel on the SPI wire.
    std::uint8_t bits_per_pixel{16};
    bool reset_active_high{};
};

// ESP-IDF QSPI panel wrapper. The caller owns the panel IO handle and its SPI
// bus. The initialization table must remain valid until the panel is deleted.
// Supply co5300DefaultInitSequence() or a board-specific table explicitly;
// panel timing, power, backlight, and QSPI pin ownership stay in the BSP.
// GPIO_NUM_NC selects the DCS software reset path.
[[nodiscard]] esp_err_t newCo5300Panel(
    esp_lcd_panel_io_handle_t io,
    const Co5300Config &config,
    esp_lcd_panel_handle_t *out_panel);
}
