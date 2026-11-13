#pragma once

#include <cstdint>

#include <driver/gpio.h>
#include <esp_err.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_dev.h>
#include <esp_lcd_panel_io.h>

#include <pdl/drivers/display/ili9882/ili9882_init_commands.hpp>

namespace pdl::display
{
enum class Ili9882State : std::uint8_t
{
    working,
    sleeping,
    low_power,
    work = working,
    sleep = sleeping,
};

using Ili9882PowerState = Ili9882State;
using Ili9882DisplayState = Ili9882State;

struct Ili9882Config
{
    esp_lcd_dsi_bus_handle_t dsi_bus{};
    const esp_lcd_dpi_panel_config_t *dpi_config{};
    Ili9882InitSequence init_sequence{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    lcd_rgb_element_order_t color_order{LCD_RGB_ELEMENT_ORDER_RGB};
    std::uint8_t lane_count{2};
    // Authoritative panel COLMOD; user-page COLMOD entries use this depth.
    std::uint8_t bits_per_pixel{24};
    bool reset_active_high{};
    // Optional diagnostic: some modules do not return DCS ID data, and the
    // ESP-IDF 5.5 DBI read path has no timeout while waiting for the RX FIFO.
    bool read_display_id{false};
};

[[nodiscard]] esp_err_t newIli9882Panel(
    esp_lcd_panel_io_handle_t io,
    const Ili9882Config &config,
    esp_lcd_panel_handle_t *out_panel);

[[nodiscard]] esp_err_t setPanelState(
    esp_lcd_panel_handle_t panel,
    Ili9882State state);

inline esp_err_t setPowerState(
    esp_lcd_panel_handle_t panel,
    Ili9882State state)
{
    return setPanelState(panel, state);
}

[[nodiscard]] Ili9882State panelState(
    esp_lcd_panel_handle_t panel) noexcept;
}
