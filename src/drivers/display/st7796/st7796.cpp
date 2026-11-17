/*
 * SPDX-FileCopyrightText: 2024-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 *
 * ST7796 MIPI protocol adapted from ESP32_Display_Panel's
 * esp_lcd_st7796_mipi.c in the T-Connection-P4-Pro PlatformIO project.
 */
#include <pdl/drivers/display/st7796/st7796.hpp>

#include <new>

#include <esp_lcd_panel_commands.h>
#include <esp_lcd_panel_interface.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <pdl/core/log.hpp>

namespace
{
struct St7796Panel
{
    esp_lcd_panel_io_handle_t io{};
    pdl::display::St7796InitSequence sequence{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    std::uint8_t madctl{};
    std::uint8_t color_order_bit{};
    std::uint8_t colmod{};
    bool reset_active_high{};
    bool initialized{};
    esp_err_t (*dpi_delete)(esp_lcd_panel_t *){};
    esp_err_t (*dpi_initialize)(esp_lcd_panel_t *){};
};

void delayMs(std::uint16_t milliseconds)
{
    if (milliseconds > 0U)
    {
        // Round up: a nonzero protocol delay must never become zero ticks.
        const TickType_t ticks =
            (static_cast<std::uint32_t>(milliseconds) * configTICK_RATE_HZ + 999U) / 1000U;
        vTaskDelay(ticks);
    }
}

esp_err_t send(St7796Panel &chip, int command,
               const void *data = nullptr, std::size_t size = 0)
{
    return esp_lcd_panel_io_tx_param(chip.io, command, data, size);
}

esp_err_t initializePanel(esp_lcd_panel_t *panel)
{
    auto &chip = *static_cast<St7796Panel *>(panel->user_data);
    if (chip.initialized)
        return ESP_ERR_INVALID_STATE;

    esp_err_t error = send(chip, LCD_CMD_MADCTL, &chip.madctl, 1);
    if (error == ESP_OK)
        error = send(chip, LCD_CMD_COLMOD, &chip.colmod, 1);
    if (error != ESP_OK)
        return error;

    for (std::size_t index = 0; index < chip.sequence.count; ++index)
    {
        const auto &entry = chip.sequence.commands[index];
        const void *data = entry.data_bytes == 0U ? nullptr : entry.data;
        std::size_t size = entry.data_bytes;
        std::uint8_t madctl{};
        if (entry.command == LCD_CMD_COLMOD)
        {
            // Prevent the reference's 0x55/0x77 writes from changing DPI depth.
            data = &chip.colmod;
            size = 1;
        }
        else if (entry.command == LCD_CMD_MADCTL)
        {
            // Keep module orientation while honoring configured RGB/BGR order.
            madctl = (entry.data[0] & ~LCD_CMD_BGR_BIT) | chip.color_order_bit;
            data = &madctl;
        }
        error = send(chip, entry.command, data, size);
        if (error != ESP_OK)
        {
            PDL_LOGE("ST7796 init command %u (0x%02X) failed: 0x%X",
                     static_cast<unsigned int>(index),
                     static_cast<unsigned int>(entry.command),
                     static_cast<unsigned int>(error));
            return error;
        }
        if (entry.command == LCD_CMD_MADCTL)
            chip.madctl = madctl;
        delayMs(entry.delay_ms);
    }

    error = chip.dpi_initialize(panel);
    if (error == ESP_OK)
    {
        chip.initialized = true;
        PDL_LOGI("ST7796 MIPI-DSI panel initialized");
    }
    return error;
}

esp_err_t deletePanel(esp_lcd_panel_t *panel)
{
    auto *chip = static_cast<St7796Panel *>(panel->user_data);
    const esp_err_t error = chip->dpi_delete(panel);
    if (error != ESP_OK)
        return error;
    if (chip->reset_gpio != GPIO_NUM_NC)
        gpio_reset_pin(chip->reset_gpio);
    delete chip;
    return ESP_OK;
}

esp_err_t resetPanel(esp_lcd_panel_t *panel)
{
    auto &chip = *static_cast<St7796Panel *>(panel->user_data);
    if (chip.initialized)
        return ESP_ERR_INVALID_STATE;
    if (chip.reset_gpio != GPIO_NUM_NC)
    {
        const int active = chip.reset_active_high ? 1 : 0;
        esp_err_t error = gpio_set_level(chip.reset_gpio, active);
        if (error != ESP_OK)
            return error;
        delayMs(10);
        error = gpio_set_level(chip.reset_gpio, !active);
        if (error != ESP_OK)
            return error;
    }
    else
    {
        const esp_err_t error = send(chip, LCD_CMD_SWRESET);
        if (error != ESP_OK)
            return error;
    }
    delayMs(120);
    return ESP_OK;
}

esp_err_t invertColor(esp_lcd_panel_t *panel, bool inverted)
{
    auto &chip = *static_cast<St7796Panel *>(panel->user_data);
    return send(chip, inverted ? LCD_CMD_INVON : LCD_CMD_INVOFF);
}

esp_err_t writeMadctl(St7796Panel &chip, std::uint8_t value)
{
    const esp_err_t error = send(chip, LCD_CMD_MADCTL, &value, 1);
    if (error == ESP_OK)
        chip.madctl = value;
    return error;
}

esp_err_t mirrorPanel(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
{
    auto &chip = *static_cast<St7796Panel *>(panel->user_data);
    std::uint8_t value = chip.madctl & ~(LCD_CMD_MX_BIT | LCD_CMD_MY_BIT);
    if (mirror_x)
        value |= LCD_CMD_MX_BIT;
    if (mirror_y)
        value |= LCD_CMD_MY_BIT;
    return writeMadctl(chip, value);
}

esp_err_t swapAxes(esp_lcd_panel_t *panel, bool swap)
{
    auto &chip = *static_cast<St7796Panel *>(panel->user_data);
    const std::uint8_t value = swap ? chip.madctl | LCD_CMD_MV_BIT
                                    : chip.madctl & ~LCD_CMD_MV_BIT;
    return writeMadctl(chip, value);
}

esp_err_t setDisplayEnabled(esp_lcd_panel_t *panel, bool enabled)
{
    auto &chip = *static_cast<St7796Panel *>(panel->user_data);
    return send(chip, enabled ? LCD_CMD_DISPON : LCD_CMD_DISPOFF);
}
}

namespace pdl::display
{
esp_err_t newSt7796Panel(
    esp_lcd_panel_io_handle_t io, const St7796Config &config,
    esp_lcd_panel_handle_t *out_panel)
{
    if (io == nullptr || config.dsi_bus == nullptr ||
        config.dpi_config == nullptr || out_panel == nullptr ||
        config.init_sequence.commands == nullptr || config.init_sequence.count == 0U ||
        config.reset_gpio < GPIO_NUM_NC ||
        (config.reset_gpio != GPIO_NUM_NC && !GPIO_IS_VALID_OUTPUT_GPIO(config.reset_gpio)))
        return ESP_ERR_INVALID_ARG;

    for (std::size_t index = 0; index < config.init_sequence.count; ++index)
    {
        const auto &entry = config.init_sequence.commands[index];
        if (entry.data_bytes > sizeof(entry.data) ||
            ((entry.command == LCD_CMD_MADCTL || entry.command == LCD_CMD_COLMOD) &&
             entry.data_bytes != 1U))
            return ESP_ERR_INVALID_ARG;
    }
    if (config.color_order != LCD_RGB_ELEMENT_ORDER_RGB &&
        config.color_order != LCD_RGB_ELEMENT_ORDER_BGR)
        return ESP_ERR_NOT_SUPPORTED;

    std::uint8_t colmod{};
    switch (config.bits_per_pixel)
    {
    case 16: colmod = 0x55; break;
    case 18: colmod = 0x66; break;
    case 24: colmod = 0x77; break;
    default: return ESP_ERR_NOT_SUPPORTED;
    }

    auto *chip = new (std::nothrow) St7796Panel{};
    if (chip == nullptr)
        return ESP_ERR_NO_MEM;
    if (config.reset_gpio != GPIO_NUM_NC)
    {
        gpio_config_t gpio{};
        gpio.pin_bit_mask = std::uint64_t{1} << config.reset_gpio;
        gpio.mode = GPIO_MODE_OUTPUT;
        esp_err_t error = gpio_config(&gpio);
        if (error == ESP_OK)
            error = gpio_set_level(config.reset_gpio, config.reset_active_high ? 0 : 1);
        if (error != ESP_OK)
        {
            gpio_reset_pin(config.reset_gpio);
            delete chip;
            return error;
        }
    }

    esp_lcd_panel_handle_t panel{};
    const esp_err_t error = esp_lcd_new_panel_dpi(config.dsi_bus, config.dpi_config, &panel);
    if (error != ESP_OK)
    {
        if (config.reset_gpio != GPIO_NUM_NC)
            gpio_reset_pin(config.reset_gpio);
        delete chip;
        return error;
    }
    chip->io = io;
    chip->sequence = config.init_sequence;
    chip->reset_gpio = config.reset_gpio;
    chip->madctl = config.color_order == LCD_RGB_ELEMENT_ORDER_BGR ? LCD_CMD_BGR_BIT : 0;
    chip->color_order_bit = chip->madctl;
    chip->colmod = colmod;
    chip->reset_active_high = config.reset_active_high;
    chip->dpi_delete = panel->del;
    chip->dpi_initialize = panel->init;
    panel->del = deletePanel;
    panel->init = initializePanel;
    panel->reset = resetPanel;
    panel->mirror = mirrorPanel;
    panel->swap_xy = swapAxes;
    panel->invert_color = invertColor;
    panel->disp_on_off = setDisplayEnabled;
    panel->user_data = chip;
    *out_panel = panel;
    return ESP_OK;
}
}
