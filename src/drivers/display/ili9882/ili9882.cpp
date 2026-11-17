#include <pdl/drivers/display/ili9882/ili9882.hpp>

#include <new>

#include <esp_lcd_panel_commands.h>
#include <esp_lcd_panel_interface.h>
#include <esp_lcd_panel_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <pdl/core/log.hpp>

namespace
{
constexpr std::uint8_t kPageCommand = 0xFF;
constexpr std::uint8_t kUserPage[] = {0x98, 0x82, 0x00};
constexpr std::uint8_t kIdleOn = 0x39;
constexpr std::uint8_t kIdleOff = 0x38;

struct Ili9882Panel
{
    esp_lcd_panel_io_handle_t io{};
    gpio_num_t reset_gpio{GPIO_NUM_NC};
    pdl::display::Ili9882InitSequence init_sequence{};
    std::uint8_t madctl{};
    std::uint8_t colmod{};
    bool reset_active_high{};
    bool read_display_id{};
    pdl::display::Ili9882State state{pdl::display::Ili9882State::sleeping};
    esp_err_t (*dpi_delete)(esp_lcd_panel_t *){};
    esp_err_t (*dpi_initialize)(esp_lcd_panel_t *){};
};

bool validSequence(const pdl::display::Ili9882InitSequence &sequence) noexcept
{
    if (sequence.count != 0U && sequence.commands == nullptr)
        return false;
    for (std::size_t index = 0; index < sequence.count; ++index)
    {
        if (sequence.commands[index].data_bytes > 32U)
            return false;
    }
    return true;
}

esp_err_t send(esp_lcd_panel_io_handle_t io, int command,
               const void *data = nullptr, std::size_t size = 0)
{
    return esp_lcd_panel_io_tx_param(io, command, data, size);
}

esp_err_t deletePanel(esp_lcd_panel_t *panel)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    auto *driver = static_cast<Ili9882Panel *>(panel->user_data);
    const esp_err_t error = driver->dpi_delete(panel);
    if (error != ESP_OK)
        return error;
    if (driver->reset_gpio != GPIO_NUM_NC)
        gpio_reset_pin(driver->reset_gpio);
    delete driver;
    return ESP_OK;
}

esp_err_t initializePanel(esp_lcd_panel_t *panel)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    auto &driver = *static_cast<Ili9882Panel *>(panel->user_data);

    if (driver.read_display_id)
    {
        std::uint8_t id[3]{};
        const esp_err_t error = esp_lcd_panel_io_rx_param(driver.io, 0x04, id, sizeof(id));
        if (error != ESP_OK)
            return error;
        PDL_LOGI("ILI9882 display ID: %02X %02X %02X", id[0], id[1], id[2]);
    }

    esp_err_t error = send(driver.io, kPageCommand, kUserPage, sizeof(kUserPage));
    if (error != ESP_OK)
        return error;
    error = send(driver.io, LCD_CMD_MADCTL, &driver.madctl, 1);
    if (error != ESP_OK)
        return error;
    error = send(driver.io, LCD_CMD_COLMOD, &driver.colmod, 1);
    if (error != ESP_OK)
        return error;

    bool user_page = true;
    for (std::size_t index = 0; index < driver.init_sequence.count; ++index)
    {
        const auto &entry = driver.init_sequence.commands[index];
        const void *data = entry.data_bytes == 0U ? nullptr : entry.data;
        std::size_t data_bytes = entry.data_bytes;
        if (user_page && entry.data_bytes != 0U && entry.command == LCD_CMD_MADCTL)
        {
            driver.madctl = static_cast<std::uint8_t>(
                (entry.data[0] & ~LCD_CMD_BGR_BIT) | (driver.madctl & LCD_CMD_BGR_BIT));
            data = &driver.madctl;
        }
        else if (user_page && entry.data_bytes != 0U && entry.command == LCD_CMD_COLMOD)
        {
            // Panel depth comes from the configuration, not the vendor table.
            data = &driver.colmod;
            data_bytes = 1;
        }
        error = send(driver.io, entry.command, data, data_bytes);
        if (error != ESP_OK)
            return error;
        if (entry.delay_ms != 0U)
            vTaskDelay(pdMS_TO_TICKS(entry.delay_ms));
        if (entry.command == kPageCommand && entry.data_bytes >= 3U)
            user_page = entry.data[0] == 0x98 && entry.data[1] == 0x82 && entry.data[2] == 0;
    }
    error = driver.dpi_initialize(panel);
    if (error == ESP_OK)
        driver.state = pdl::display::Ili9882State::working;
    return error;
}

esp_err_t resetPanel(esp_lcd_panel_t *panel)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    auto &driver = *static_cast<Ili9882Panel *>(panel->user_data);
    if (driver.reset_gpio != GPIO_NUM_NC)
    {
        const int active = driver.reset_active_high ? 1 : 0;
        gpio_set_level(driver.reset_gpio, !active);
        vTaskDelay(pdMS_TO_TICKS(5));
        gpio_set_level(driver.reset_gpio, active);
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(driver.reset_gpio, !active);
        vTaskDelay(pdMS_TO_TICKS(120));
        return ESP_OK;
    }
    const esp_err_t error = send(driver.io, LCD_CMD_SWRESET);
    if (error == ESP_OK)
        vTaskDelay(pdMS_TO_TICKS(120));
    return error;
}

esp_err_t invertColor(esp_lcd_panel_t *panel, bool inverted)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    return send(static_cast<Ili9882Panel *>(panel->user_data)->io,
                inverted ? LCD_CMD_INVON : LCD_CMD_INVOFF);
}

esp_err_t mirrorPanel(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    auto &driver = *static_cast<Ili9882Panel *>(panel->user_data);
    std::uint8_t value = driver.madctl;
    value = mirror_x ? static_cast<std::uint8_t>(value | 1U)
                     : static_cast<std::uint8_t>(value & ~1U);
    value = mirror_y ? static_cast<std::uint8_t>(value | 2U)
                     : static_cast<std::uint8_t>(value & ~2U);
    const esp_err_t error = send(driver.io, LCD_CMD_MADCTL, &value, 1);
    if (error == ESP_OK)
        driver.madctl = value;
    return error;
}

esp_err_t displayOnOff(esp_lcd_panel_t *panel, bool on)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    return pdl::display::setPanelState(
        panel, on ? pdl::display::Ili9882State::working
                  : pdl::display::Ili9882State::sleeping);
}

esp_err_t displaySleep(esp_lcd_panel_t *panel, bool sleep)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    return pdl::display::setPanelState(
        panel, sleep ? pdl::display::Ili9882State::sleeping
                     : pdl::display::Ili9882State::working);
}
}

namespace pdl::display
{
esp_err_t newIli9882Panel(esp_lcd_panel_io_handle_t io,
                          const Ili9882Config &config,
                          esp_lcd_panel_handle_t *out_panel)
{
    if (io == nullptr || config.dsi_bus == nullptr || config.dpi_config == nullptr ||
        out_panel == nullptr || config.lane_count != 2U ||
        (config.reset_gpio != GPIO_NUM_NC && !GPIO_IS_VALID_OUTPUT_GPIO(config.reset_gpio)))
        return ESP_ERR_INVALID_ARG;
    Ili9882InitSequence sequence = config.init_sequence;
    if (sequence.commands == nullptr && sequence.count == 0U)
        sequence = ili9882BoardInitSequence();
    if (!validSequence(sequence))
        return ESP_ERR_INVALID_ARG;

    std::uint8_t colmod{};
    switch (config.bits_per_pixel)
    {
    case 16: colmod = 0x55; break;
    case 18: colmod = 0x66; break;
    case 24: colmod = 0x77; break;
    default: return ESP_ERR_NOT_SUPPORTED;
    }

    auto *driver = new (std::nothrow) Ili9882Panel{};
    if (driver == nullptr)
        return ESP_ERR_NO_MEM;
    driver->io = io;
    driver->reset_gpio = config.reset_gpio;
    driver->init_sequence = sequence;
    driver->colmod = colmod;
    driver->reset_active_high = config.reset_active_high;
    driver->read_display_id = config.read_display_id;
    driver->madctl = config.color_order == LCD_RGB_ELEMENT_ORDER_BGR ? LCD_CMD_BGR_BIT : 0;
    if (config.color_order != LCD_RGB_ELEMENT_ORDER_RGB &&
        config.color_order != LCD_RGB_ELEMENT_ORDER_BGR)
    {
        delete driver;
        return ESP_ERR_NOT_SUPPORTED;
    }

    if (config.reset_gpio != GPIO_NUM_NC)
    {
        gpio_config_t reset_config{};
        reset_config.pin_bit_mask = std::uint64_t{1} << config.reset_gpio;
        reset_config.mode = GPIO_MODE_OUTPUT;
        const esp_err_t error = gpio_config(&reset_config);
        if (error != ESP_OK)
        {
            delete driver;
            return error;
        }
    }

    esp_lcd_panel_handle_t panel{};
    esp_err_t error = esp_lcd_new_panel_dpi(config.dsi_bus, config.dpi_config, &panel);
    if (error != ESP_OK)
    {
        if (config.reset_gpio != GPIO_NUM_NC)
            gpio_reset_pin(config.reset_gpio);
        delete driver;
        return error;
    }

    driver->dpi_delete = panel->del;
    driver->dpi_initialize = panel->init;
    panel->del = deletePanel;
    panel->init = initializePanel;
    panel->reset = resetPanel;
    panel->invert_color = invertColor;
    panel->mirror = mirrorPanel;
    panel->disp_on_off = displayOnOff;
    panel->disp_sleep = displaySleep;
    panel->user_data = driver;
    *out_panel = panel;
    return ESP_OK;
}

esp_err_t setPanelState(esp_lcd_panel_handle_t panel, Ili9882State state)
{
    if (panel == nullptr || panel->user_data == nullptr)
        return ESP_ERR_INVALID_ARG;
    auto &driver = *static_cast<Ili9882Panel *>(panel->user_data);
    esp_err_t error = ESP_OK;
    switch (state)
    {
    case Ili9882State::working:
        error = send(driver.io,
                     driver.state == Ili9882State::low_power ? kIdleOff : LCD_CMD_SLPOUT);
        if (error == ESP_OK)
            vTaskDelay(pdMS_TO_TICKS(120));
        if (error == ESP_OK)
            error = send(driver.io, LCD_CMD_DISPON);
        break;
    case Ili9882State::sleeping:
        error = send(driver.io, LCD_CMD_DISPOFF);
        if (error == ESP_OK)
            error = send(driver.io, LCD_CMD_SLPIN);
        if (error == ESP_OK)
            vTaskDelay(pdMS_TO_TICKS(120));
        break;
    case Ili9882State::low_power:
        error = send(driver.io, LCD_CMD_DISPON);
        if (error == ESP_OK)
            error = send(driver.io, kIdleOn);
        break;
    default:
        return ESP_ERR_INVALID_ARG;
    }
    if (error == ESP_OK)
        driver.state = state;
    return error;
}

Ili9882State panelState(esp_lcd_panel_handle_t panel) noexcept
{
    if (panel == nullptr || panel->user_data == nullptr)
        return Ili9882State::sleeping;
    return static_cast<Ili9882Panel *>(panel->user_data)->state;
}
}
