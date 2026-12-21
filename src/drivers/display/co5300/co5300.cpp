/*
 * SPDX-FileCopyrightText: 2025 KODE DIY, SL
 * SPDX-License-Identifier: Apache-2.0
 *
 * ESP-IDF panel wrapper ported from the supplied esp_lcd_co5300.c reference.
 */
#include <pdl/drivers/display/co5300/co5300.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <esp_lcd_panel_interface.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>

#include <pdl/core/log.hpp>

#include "co5300_registers.hpp"

namespace
{
    using pdl::display::Co5300InitSequence;
    using pdl::display::co5300::detail::kBgrBit;
    using pdl::display::co5300::detail::kColumnAddressSet;
    using pdl::display::co5300::detail::kDisplayOff;
    using pdl::display::co5300::detail::kDisplayOn;
    using pdl::display::co5300::detail::kInvertOff;
    using pdl::display::co5300::detail::kInvertOn;
    using pdl::display::co5300::detail::kMemoryDataAccessControl;
    using pdl::display::co5300::detail::kMemoryWrite;
    using pdl::display::co5300::detail::kMirrorXBit;
    using pdl::display::co5300::detail::kMirrorYBit;
    using pdl::display::co5300::detail::kPixelFormat;
using pdl::display::co5300::detail::kReadCommandOpcode;
    using pdl::display::co5300::detail::kRowAddressSet;
    using pdl::display::co5300::detail::kSoftwareReset;
    using pdl::display::co5300::detail::kWriteColorOpcode;
    using pdl::display::co5300::detail::kWriteCommandOpcode;
using pdl::display::co5300::detail::kDisplayId;

    struct Co5300Panel
    {
        esp_lcd_panel_t base{};
        esp_lcd_panel_io_handle_t io{};
        gpio_num_t reset_gpio{GPIO_NUM_NC};
        int x_gap{};
        int y_gap{};
        std::uint8_t fb_bits_per_pixel{};
        std::uint8_t madctl{};
        std::uint8_t colmod{};
        Co5300InitSequence init_sequence{};
        bool reset_active_high{};
        bool initialized{};
    };

    bool isValidResetGpio(gpio_num_t gpio) noexcept
    {
        return gpio == GPIO_NUM_NC || GPIO_IS_VALID_OUTPUT_GPIO(gpio);
    }

    bool isValidInitSequence(const Co5300InitSequence &sequence) noexcept
    {
        if (sequence.commands == nullptr || sequence.count == 0U)
            return false;

        for (std::size_t index = 0; index < sequence.count; ++index)
        {
            const auto &entry = sequence.commands[index];
            if (entry.data_bytes > sizeof(entry.data))
                return false;
            if ((entry.command == kMemoryDataAccessControl ||
                 entry.command == kPixelFormat) &&
                entry.data_bytes != 1U)
                return false;
        }
        return true;
    }

    esp_err_t pixelFormatForBits(
        std::uint8_t bits_per_pixel,
        std::uint8_t &colmod,
        std::uint8_t &framebuffer_bits_per_pixel) noexcept
    {
        switch (bits_per_pixel)
        {
        case 16:
            colmod = 0x55U;
            framebuffer_bits_per_pixel = 16U;
            return ESP_OK;
        case 18:
            colmod = 0x66U;
            framebuffer_bits_per_pixel = 24U;
            return ESP_OK;
        case 24:
            colmod = 0x77U;
            framebuffer_bits_per_pixel = 24U;
            return ESP_OK;
        default:
            return ESP_ERR_NOT_SUPPORTED;
        }
    }

    int encodedCommand(std::uint8_t command, std::uint32_t opcode) noexcept
    {
        return static_cast<int>((opcode << 24U) |
                                (static_cast<std::uint32_t>(command) << 8U));
    }

    esp_err_t sendCommand(
        Co5300Panel &panel,
        std::uint8_t command,
        const void *data = nullptr,
        std::size_t data_bytes = 0U)
    {
        return esp_lcd_panel_io_tx_param(
            panel.io, encodedCommand(command, kWriteCommandOpcode), data, data_bytes);
    }

    esp_err_t sendColor(
        Co5300Panel &panel,
        const void *data,
        std::size_t data_bytes)
    {
        return esp_lcd_panel_io_tx_color(
            panel.io,
            encodedCommand(kMemoryWrite, kWriteColorOpcode),
            data,
            data_bytes);
    }

    void delayMs(std::uint32_t delay_ms) noexcept
    {
        if (delay_ms > 0U)
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }

    esp_err_t deletePanel(esp_lcd_panel_t *panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;

        auto *driver = static_cast<Co5300Panel *>(panel->user_data);
        if (driver->reset_gpio != GPIO_NUM_NC)
            gpio_reset_pin(driver->reset_gpio);
        delete driver;
        return ESP_OK;
    }

    esp_err_t resetPanel(esp_lcd_panel_t *panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;

        auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
        if (driver.initialized)
            return ESP_ERR_INVALID_STATE;

        if (driver.reset_gpio != GPIO_NUM_NC)
        {
            const int active = driver.reset_active_high ? 1 : 0;
            const int inactive = !active;
            esp_err_t error = gpio_set_level(driver.reset_gpio, inactive);
            if (error != ESP_OK)
                return error;
            delayMs(10U);
            error = gpio_set_level(driver.reset_gpio, active);
            if (error != ESP_OK)
                return error;
            delayMs(10U);
            error = gpio_set_level(driver.reset_gpio, inactive);
            if (error != ESP_OK)
                return error;
            delayMs(50U);
            return ESP_OK;
        }

        const esp_err_t error = sendCommand(driver, kSoftwareReset);
        if (error != ESP_OK)
            return error;
        delayMs(80U);
        return ESP_OK;
    }

    esp_err_t initializePanel(esp_lcd_panel_t *panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;

        auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
        if (driver.initialized)
            return ESP_ERR_INVALID_STATE;

        // Keep the power-on command order identical to the board reference
        // sequence. In particular, do not send MADCTL or COLMOD before the
        // CO5300 password-page unlock. The supplied module sequence contains
        // the COLMOD command at its required position.
        esp_err_t error = ESP_OK;

        for (std::size_t index = 0; index < driver.init_sequence.count; ++index)
        {
            const auto &entry = driver.init_sequence.commands[index];
            const void *data = entry.data_bytes == 0U ? nullptr : entry.data;
            std::size_t data_bytes = entry.data_bytes;
            std::uint8_t command_data{};

            if (entry.command == kMemoryDataAccessControl)
            {
                command_data = (entry.data[0] & static_cast<std::uint8_t>(~kBgrBit)) |
                               (driver.madctl & kBgrBit);
                data = &command_data;
                data_bytes = 1U;
            }
            else if (entry.command == kPixelFormat)
            {
                data = &driver.colmod;
                data_bytes = 1U;
            }

            error = sendCommand(driver, entry.command, data, data_bytes);
            if (error != ESP_OK)
            {
                PDL_LOGE(
                    "CO5300 init command %u (0x%02X) failed: 0x%X",
                    static_cast<unsigned int>(index),
                    static_cast<unsigned int>(entry.command),
                    static_cast<unsigned int>(error));
                return error;
            }
            if (entry.command == kMemoryDataAccessControl)
                driver.madctl = command_data;
            delayMs(entry.delay_ms);
        }

        driver.initialized = true;
        PDL_LOGI("CO5300 panel initialized");
        return ESP_OK;
    }

    esp_err_t drawBitmap(
        esp_lcd_panel_t *panel,
        int x_start,
        int y_start,
        int x_end,
        int y_end,
        const void *color_data)
    {
        if (panel == nullptr || panel->user_data == nullptr || color_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        if (x_start < 0 || y_start < 0 || x_start >= x_end || y_start >= y_end)
            return ESP_ERR_INVALID_ARG;

        auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
        const std::int64_t x0 = static_cast<std::int64_t>(x_start) + driver.x_gap;
        const std::int64_t y0 = static_cast<std::int64_t>(y_start) + driver.y_gap;
        const std::int64_t x1 = static_cast<std::int64_t>(x_end) + driver.x_gap;
        const std::int64_t y1 = static_cast<std::int64_t>(y_end) + driver.y_gap;
        if (x0 < 0 || y0 < 0 || x1 <= x0 || y1 <= y0 ||
            x1 > 0x10000LL || y1 > 0x10000LL)
            return ESP_ERR_INVALID_ARG;

        const std::uint64_t pixel_count =
            static_cast<std::uint64_t>(x1 - x0) * static_cast<std::uint64_t>(y1 - y0);
        const std::uint64_t bytes =
            pixel_count * static_cast<std::uint64_t>(driver.fb_bits_per_pixel) / 8U;
        if (bytes > std::numeric_limits<std::size_t>::max())
            return ESP_ERR_INVALID_SIZE;

        const std::uint16_t x0_u = static_cast<std::uint16_t>(x0);
        const std::uint16_t x1_u = static_cast<std::uint16_t>(x1 - 1);
        const std::uint16_t y0_u = static_cast<std::uint16_t>(y0);
        const std::uint16_t y1_u = static_cast<std::uint16_t>(y1 - 1);
        const std::uint8_t column_data[]{
            static_cast<std::uint8_t>(x0_u >> 8U), static_cast<std::uint8_t>(x0_u),
            static_cast<std::uint8_t>(x1_u >> 8U), static_cast<std::uint8_t>(x1_u)};
        const std::uint8_t row_data[]{
            static_cast<std::uint8_t>(y0_u >> 8U), static_cast<std::uint8_t>(y0_u),
            static_cast<std::uint8_t>(y1_u >> 8U), static_cast<std::uint8_t>(y1_u)};

        esp_err_t error = sendCommand(driver, kColumnAddressSet, column_data, sizeof(column_data));
        if (error == ESP_OK)
            error = sendCommand(driver, kRowAddressSet, row_data, sizeof(row_data));
        if (error == ESP_OK)
            error = sendColor(driver, color_data, static_cast<std::size_t>(bytes));
        return error;
    }

    esp_err_t invertColor(esp_lcd_panel_t *panel, bool inverted)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
        return sendCommand(driver, inverted ? kInvertOn : kInvertOff);
    }

    esp_err_t mirrorPanel(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
        std::uint8_t value = driver.madctl & static_cast<std::uint8_t>(~(kMirrorXBit | kMirrorYBit));
        if (mirror_x)
            value |= kMirrorXBit;
        if (mirror_y)
            value |= kMirrorYBit;
        const esp_err_t error = sendCommand(driver, kMemoryDataAccessControl, &value, 1U);
        if (error == ESP_OK)
            driver.madctl = value;
        return error;
    }

    esp_err_t swapAxes(esp_lcd_panel_t *, bool)
    {
        return ESP_ERR_NOT_SUPPORTED;
    }

    esp_err_t setGap(esp_lcd_panel_t *panel, int x_gap, int y_gap)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
        driver.x_gap = x_gap;
        driver.y_gap = y_gap;
        return ESP_OK;
    }

    esp_err_t displayOnOff(esp_lcd_panel_t *panel, bool enabled)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
        return sendCommand(driver, enabled ? kDisplayOn : kDisplayOff);
    }
}

namespace pdl::display
{
namespace
{
    constexpr std::uint8_t kWriteDisplayBrightness = 0x51U;
    constexpr std::uint8_t kMaximumBrightnessPercent = 100U;
    constexpr std::uint16_t kMaximumBrightnessValue = 255U;
}

esp_err_t readCo5300Id(esp_lcd_panel_io_handle_t io, std::uint32_t &id)
{
    if (io == nullptr)
        return ESP_ERR_INVALID_ARG;

    std::uint8_t data[3]{};
    const esp_err_t error = esp_lcd_panel_io_rx_param(
        io, encodedCommand(kDisplayId, kReadCommandOpcode), data, sizeof(data));
    if (error != ESP_OK)
        return error;

    id = (static_cast<std::uint32_t>(data[0]) << 16U) |
         (static_cast<std::uint32_t>(data[1]) << 8U) |
         static_cast<std::uint32_t>(data[2]);
    return ESP_OK;
}

esp_err_t setCo5300Brightness(
    esp_lcd_panel_handle_t panel,
    std::uint8_t brightness_percent)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    if (brightness_percent > kMaximumBrightnessPercent)
        return ESP_ERR_INVALID_ARG;

    auto &driver = *static_cast<Co5300Panel *>(panel->user_data);
    if (!driver.initialized)
        return ESP_ERR_INVALID_STATE;

    const std::uint8_t brightness = static_cast<std::uint8_t>(
        (static_cast<std::uint16_t>(kMaximumBrightnessValue) * brightness_percent) /
        kMaximumBrightnessPercent);
    return sendCommand(driver, kWriteDisplayBrightness, &brightness, sizeof(brightness));
}

    esp_err_t newCo5300Panel(
        esp_lcd_panel_io_handle_t io,
        const Co5300Config &config,
        esp_lcd_panel_handle_t *out_panel)
    {
        if (io == nullptr || out_panel == nullptr ||
            !isValidResetGpio(config.reset_gpio) ||
            !isValidInitSequence(config.init_sequence))
            return ESP_ERR_INVALID_ARG;
        if (config.color_order != LCD_RGB_ELEMENT_ORDER_RGB &&
            config.color_order != LCD_RGB_ELEMENT_ORDER_BGR)
            return ESP_ERR_NOT_SUPPORTED;

        std::uint8_t colmod{};
        std::uint8_t framebuffer_bits_per_pixel{};
        esp_err_t error = pixelFormatForBits(
            config.bits_per_pixel, colmod, framebuffer_bits_per_pixel);
        if (error != ESP_OK)
            return error;

        auto *driver = new (std::nothrow) Co5300Panel{};
        if (driver == nullptr)
            return ESP_ERR_NO_MEM;

        if (config.reset_gpio != GPIO_NUM_NC)
        {
            gpio_config_t gpio{};
            gpio.pin_bit_mask = std::uint64_t{1} << config.reset_gpio;
            gpio.mode = GPIO_MODE_OUTPUT;
            error = gpio_config(&gpio);
            if (error == ESP_OK)
                error = gpio_set_level(config.reset_gpio, config.reset_active_high ? 0 : 1);
            if (error != ESP_OK)
            {
                gpio_reset_pin(config.reset_gpio);
                delete driver;
                return error;
            }
        }

        driver->io = io;
        driver->reset_gpio = config.reset_gpio;
        driver->reset_active_high = config.reset_active_high;
        driver->init_sequence = config.init_sequence;
        driver->madctl = config.color_order == LCD_RGB_ELEMENT_ORDER_BGR ? kBgrBit : 0U;
        driver->colmod = colmod;
        driver->fb_bits_per_pixel = framebuffer_bits_per_pixel;
        driver->base.del = deletePanel;
        driver->base.reset = resetPanel;
        driver->base.init = initializePanel;
        driver->base.draw_bitmap = drawBitmap;
        driver->base.invert_color = invertColor;
        driver->base.set_gap = setGap;
        driver->base.mirror = mirrorPanel;
        driver->base.swap_xy = swapAxes;
        driver->base.disp_on_off = displayOnOff;
        driver->base.user_data = driver;
        *out_panel = &driver->base;
        return ESP_OK;
    }
}
