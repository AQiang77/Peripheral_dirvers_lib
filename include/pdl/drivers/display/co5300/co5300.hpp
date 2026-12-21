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
    // Supported panel input formats are RGB565 (16), RGB666 (18), and RGB888
    // (24). RGB666 and RGB888 transfers use three bytes per pixel on the SPI wire.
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

/// Read the three-byte DCS display ID (command 0x04) from a CO5300 panel.
/// The panel must be reset and the panel IO must remain owned by the caller.
[[nodiscard]] esp_err_t readCo5300Id(
    esp_lcd_panel_io_handle_t io,
    std::uint32_t &id);

/// Set the CO5300 hardware brightness register (DCS command 0x51).
/// The percentage is converted to the controller's 8-bit range 0..255.
[[nodiscard]] esp_err_t setCo5300Brightness(
    esp_lcd_panel_handle_t panel,
    std::uint8_t brightness_percent);
}
