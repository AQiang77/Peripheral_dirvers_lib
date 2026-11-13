/*
 * Controller protocol ported from the supplied esp_lcd_jd9365.c:
 * SPDX-FileCopyrightText: 2024 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 */
#include <pdl/drivers/display/jd9365da/jd9365da.hpp>

#include <new>

#include <esp_lcd_panel_commands.h>
#include <esp_lcd_panel_interface.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <pdl/core/log.hpp>

namespace
{
constexpr int kPageCommand = 0xE0;
constexpr std::uint8_t kUserPage = 0;
constexpr int kLaneCommand = 0x80;
constexpr std::uint8_t kGateScanBit = 1U << 0U;
constexpr std::uint8_t kSourceScanBit = 1U << 1U;

struct Jd9365daPanel
{
    esp_lcd_panel_io_handle_t io{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    pdl::display::Jd9365daInitSequence sequence{};
    std::uint8_t madctl{};
    std::uint8_t colmod{};
    std::uint8_t lane_value{};
    bool reset_active_high{};
    bool read_display_id{};
    esp_err_t (*dpi_delete)(esp_lcd_panel_t *){};
    esp_err_t (*dpi_initialize)(esp_lcd_panel_t *){};
};

esp_err_t send(Jd9365daPanel &chip, int command,
               const void *data = nullptr, std::size_t size = 0)
{
    return esp_lcd_panel_io_tx_param(chip.io, command, data, size);
}

esp_err_t selectUserPage(Jd9365daPanel &chip)
{
    return send(chip, kPageCommand, &kUserPage, 1);
}

esp_err_t initializePanel(esp_lcd_panel_t *panel)
{
    auto &chip = *static_cast<Jd9365daPanel *>(panel->user_data);
    if (chip.read_display_id)
    {
        std::uint8_t id[3]{};
        const esp_err_t error = esp_lcd_panel_io_rx_param(chip.io, 0x04, id, sizeof(id));
        if (error != ESP_OK)
            return error;
        // The supplied source provides no expected ID; log without guessing.
        PDL_LOGI("JD9365DA ID: %02X %02X %02X",
                 static_cast<unsigned int>(id[0]),
                 static_cast<unsigned int>(id[1]),
                 static_cast<unsigned int>(id[2]));
    }

    esp_err_t error = selectUserPage(chip);
    if (error == ESP_OK)
        error = send(chip, LCD_CMD_MADCTL, &chip.madctl, 1);
    if (error == ESP_OK)
        error = send(chip, LCD_CMD_COLMOD, &chip.colmod, 1);
    if (error == ESP_OK)
        error = send(chip, kLaneCommand, &chip.lane_value, 1);
    if (error != ESP_OK)
        return error;

    bool user_page = true;
    for (std::size_t index = 0; index < chip.sequence.count; ++index)
    {
        const auto &entry = chip.sequence.commands[index];
        const void *data = entry.data_bytes == 0U ? nullptr : entry.data;
        std::size_t data_bytes = entry.data_bytes;
        if (user_page && entry.data_bytes > 0U && entry.command == LCD_CMD_COLMOD)
        {
            // Panel depth comes from the configuration, not the vendor table.
            data = &chip.colmod;
            data_bytes = 1;
        }
        error = send(chip, entry.command,
                     data, data_bytes);
        if (error != ESP_OK)
        {
            PDL_LOGE("JD9365DA command %u (0x%02X) failed: 0x%X",
                     static_cast<unsigned int>(index),
                     static_cast<unsigned int>(entry.command),
                     static_cast<unsigned int>(error));
            return error;
        }
        if (user_page && entry.data_bytes > 0U)
        {
            if (entry.command == LCD_CMD_MADCTL)
                chip.madctl = entry.data[0];
        }
        if (entry.command == kPageCommand && entry.data_bytes > 0U)
            user_page = entry.data[0] == kUserPage;
        if (entry.delay_ms > 0U)
            vTaskDelay(pdMS_TO_TICKS(entry.delay_ms));
    }
    // Subsequent DCS operations must address the user register page.
    error = selectUserPage(chip);
    if (error == ESP_OK)
        error = chip.dpi_initialize(panel);
    if (error == ESP_OK)
        PDL_LOGI("JD9365DA panel initialized");
    return error;
}

esp_err_t deletePanel(esp_lcd_panel_t *panel)
{
    auto *chip = static_cast<Jd9365daPanel *>(panel->user_data);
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
    auto &chip = *static_cast<Jd9365daPanel *>(panel->user_data);
    if (chip.reset_gpio != GPIO_NUM_NC)
    {
        const int active = chip.reset_active_high ? 1 : 0;
        esp_err_t error = gpio_set_level(chip.reset_gpio, !active);
        if (error != ESP_OK)
            return error;
        vTaskDelay(pdMS_TO_TICKS(5));
        error = gpio_set_level(chip.reset_gpio, active);
        if (error != ESP_OK)
            return error;
        vTaskDelay(pdMS_TO_TICKS(10));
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
    vTaskDelay(pdMS_TO_TICKS(120));
    return ESP_OK;
}

esp_err_t invertColor(esp_lcd_panel_t *panel, bool inverted)
{
    auto &chip = *static_cast<Jd9365daPanel *>(panel->user_data);
    return send(chip, inverted ? LCD_CMD_INVON : LCD_CMD_INVOFF);
}

esp_err_t mirrorPanel(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
{
    auto &chip = *static_cast<Jd9365daPanel *>(panel->user_data);
    std::uint8_t value = chip.madctl;
    value = mirror_x ? static_cast<std::uint8_t>(value | kGateScanBit)
                     : static_cast<std::uint8_t>(value & ~kGateScanBit);
    value = mirror_y ? static_cast<std::uint8_t>(value | kSourceScanBit)
                     : static_cast<std::uint8_t>(value & ~kSourceScanBit);
    const esp_err_t error = send(chip, LCD_CMD_MADCTL, &value, 1);
    if (error == ESP_OK)
        chip.madctl = value;
    return error;
}

esp_err_t setDisplayEnabled(esp_lcd_panel_t *panel, bool enabled)
{
    auto &chip = *static_cast<Jd9365daPanel *>(panel->user_data);
    return send(chip, enabled ? LCD_CMD_DISPON : LCD_CMD_DISPOFF);
}

esp_err_t setSleep(esp_lcd_panel_t *panel, bool sleep)
{
    auto &chip = *static_cast<Jd9365daPanel *>(panel->user_data);
    const esp_err_t error = send(chip, sleep ? LCD_CMD_SLPIN : LCD_CMD_SLPOUT);
    if (error == ESP_OK)
        vTaskDelay(pdMS_TO_TICKS(120));
    return error;
}
}

namespace pdl::display
{
esp_err_t newJd9365daPanel(
    esp_lcd_panel_io_handle_t io, const Jd9365daConfig &config,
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
        if (entry.data_bytes > sizeof(entry.data))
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
    std::uint8_t lane_value{};
    switch (config.lane_count)
    {
    case 1: lane_value = 0x00; break;
    case 2: lane_value = 0x01; break;
    case 3: lane_value = 0x10; break;
    case 4: lane_value = 0x11; break;
    default: return ESP_ERR_INVALID_ARG;
    }

    auto *chip = new (std::nothrow) Jd9365daPanel{};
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
    chip->reset_gpio = config.reset_gpio;
    chip->sequence = config.init_sequence;
    chip->madctl = config.color_order == LCD_RGB_ELEMENT_ORDER_BGR ? LCD_CMD_BGR_BIT : 0;
    chip->colmod = colmod;
    chip->lane_value = lane_value;
    chip->reset_active_high = config.reset_active_high;
    chip->read_display_id = config.read_display_id;
    chip->dpi_delete = panel->del;
    chip->dpi_initialize = panel->init;
    panel->del = deletePanel;
    panel->init = initializePanel;
    panel->reset = resetPanel;
    panel->invert_color = invertColor;
    panel->mirror = mirrorPanel;
    panel->disp_on_off = setDisplayEnabled;
    panel->disp_sleep = setSleep;
    panel->user_data = chip;
    *out_panel = panel;
    return ESP_OK;
}
}
