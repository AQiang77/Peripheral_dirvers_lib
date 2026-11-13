#include <pdl/drivers/display/jd9365/jd9365.hpp>

#include <cstdlib>
#include <new>

#include <esp_intr_alloc.h>
#include <esp_lcd_panel_commands.h>
#include <esp_lcd_panel_interface.h>
#include <esp_lcd_panel_ops.h>
#include <esp_pm.h>
#include <esp_private/dw_gdma.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <hal/mipi_dsi_brg_ll.h>
#include <hal/mipi_dsi_host_ll.h>
#include <hal/mipi_dsi_ll.h>
#include <hal/dw_gdma_ll.h>

#include <pdl/core/log.hpp>

namespace
{
typedef struct esp_async_fbcpy_context_t *esp_async_fbcpy_handle_t;

    constexpr int kPageCommand = 0xE0;
    constexpr std::uint8_t kUserPage = 0x00;
    constexpr int kDsiInterfaceCommand = 0x80;
    constexpr std::uint8_t kGateScanBit = 1U << 0U;
    constexpr std::uint8_t kSourceScanBit = 1U << 1U;

    struct Jd9365Panel
    {
        esp_lcd_panel_io_handle_t io{};
        gpio_num_t reset_gpio{GPIO_NUM_NC};
        pdl::display::Jd9365InitSequence init_sequence{};
        std::uint8_t madctl{};
        std::uint8_t colmod{};
        std::uint8_t lane_count{};
        bool reset_active_high{};
        bool read_display_id{};
        esp_err_t (*dpi_delete)(esp_lcd_panel_t *panel){};
        esp_err_t (*dpi_initialize)(esp_lcd_panel_t *panel){};
        esp_lcd_panel_t *dpi_panel{};
    };

    // The ESP-IDF DPI panel keeps its DMA objects private.  JD9365 owns the
    // outer panel wrapper, so retain the DPI base pointer and mirror the
    // stable IDF 5.5.3 prefix needed to suspend/resume its existing channel
    // and link lists without calling dpi_panel_init() again.
    constexpr std::size_t kDpiPanelMaxFrameBuffers = 3;
    struct DpiPanelState
    {
        esp_lcd_panel_t base;
        esp_lcd_dsi_bus_handle_t bus{};
        std::uint8_t virtual_channel{};
        std::uint8_t cur_fb_index{};
        std::uint8_t num_fbs{};
        std::uint8_t *frame_buffers[kDpiPanelMaxFrameBuffers]{};
        std::uint32_t h_pixels{};
        std::uint32_t v_pixels{};
        std::size_t frame_buffer_size{};
        std::size_t bits_per_pixel{};
        lcd_color_format_t input_color_format{};
        lcd_color_format_t output_color_format{};
        dw_gdma_channel_handle_t dma_channel{};
        intr_handle_t bridge_interrupt{};
        dw_gdma_link_list_handle_t link_lists[kDpiPanelMaxFrameBuffers]{};
        esp_async_fbcpy_handle_t framebuffer_copy{};
        SemaphoreHandle_t draw_semaphore{};
        esp_pm_lock_handle_t pm_lock{};
    };

    esp_err_t deletePanel(esp_lcd_panel_t *panel);
    esp_err_t initializePanel(esp_lcd_panel_t *panel);
    esp_err_t resetJd9365Controller(Jd9365Panel &jd9365);
    esp_err_t resynchronizeJd9365Receiver(Jd9365Panel &jd9365);
    esp_err_t resetPanel(esp_lcd_panel_t *panel);
    esp_err_t invertColor(esp_lcd_panel_t *panel, bool inverted);
    esp_err_t mirrorPanel(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y);
    esp_err_t setDisplayEnabled(esp_lcd_panel_t *panel, bool enabled);
    esp_err_t setSleep(esp_lcd_panel_t *panel, bool sleep);

    bool isValidSequence(const pdl::display::Jd9365InitSequence &sequence)
    {
        if (sequence.count > 0U && sequence.commands == nullptr)
            return false;

        for (std::size_t index = 0; index < sequence.count; ++index)
        {
            const auto &command = sequence.commands[index];
            if (command.data_bytes > 0U && command.data == nullptr)
                return false;
        }
        return true;
    }

    esp_err_t colorModeForBits(std::uint8_t bits_per_pixel, std::uint8_t &colmod)
    {
        switch (bits_per_pixel)
        {
        case 16:
            colmod = 0x55;
            return ESP_OK;
        case 18:
            colmod = 0x66;
            return ESP_OK;
        case 24:
            colmod = 0x77;
            return ESP_OK;
        default:
            return ESP_ERR_NOT_SUPPORTED;
        }
    }

    esp_err_t laneCommand(std::uint8_t lane_count, std::uint8_t &command)
    {
        switch (lane_count)
        {
        case 1:
            command = 0x00;
            return ESP_OK;
        case 2:
            command = 0x01;
            return ESP_OK;
        case 3:
            command = 0x10;
            return ESP_OK;
        case 4:
            command = 0x11;
            return ESP_OK;
        default:
            return ESP_ERR_INVALID_ARG;
        }
    }

    esp_err_t sendCommand(
        esp_lcd_panel_io_handle_t io,
        int command,
        const void *data,
        std::size_t data_bytes)
    {
        return esp_lcd_panel_io_tx_param(io, command, data, data_bytes);
    }

    esp_err_t sendConfiguration(
        Jd9365Panel &jd9365,
        bool read_display_id)
    {
        std::uint8_t lane_value{};
        esp_err_t error = laneCommand(jd9365.lane_count, lane_value);
        if (error != ESP_OK)
            return error;

        // std::size_t command_index = 0;
        const auto send_init_command = [&](int command, const void *data, std::size_t data_bytes)
            -> esp_err_t
        {
            // const std::size_t index = command_index++;
            // PDL_LOGI(
            //     "JD9365 init[%u] begin: command=0x%02X, bytes=%u",
            //     static_cast<unsigned int>(index),
            //     static_cast<unsigned int>(command),
            //     static_cast<unsigned int>(data_bytes));
            const esp_err_t result =
                sendCommand(jd9365.io, command, data, data_bytes);
            // PDL_LOGI(
            //     "JD9365 init[%u] end: command=0x%02X, status=0x%X",
            //     static_cast<unsigned int>(index),
            //     static_cast<unsigned int>(command),
            //     static_cast<unsigned int>(result));
            return result;
        };

        if (read_display_id && jd9365.read_display_id)
        {
            std::uint8_t id[3]{};
            error = esp_lcd_panel_io_rx_param(jd9365.io, 0x04, id, sizeof(id));
            if (error != ESP_OK)
                return error;
            PDL_LOGI("JD9365 display ID: %02X %02X %02X", id[0], id[1], id[2]);
        }

        const std::uint8_t user_page[]{kUserPage};
        error = send_init_command(kPageCommand, user_page, sizeof(user_page));
        if (error != ESP_OK)
            return error;
        error = send_init_command(LCD_CMD_MADCTL, &jd9365.madctl, 1);
        if (error != ESP_OK)
            return error;
        error = send_init_command(LCD_CMD_COLMOD, &jd9365.colmod, 1);
        if (error != ESP_OK)
            return error;
        error = send_init_command(kDsiInterfaceCommand, &lane_value, 1);
        if (error != ESP_OK)
            return error;

        bool on_user_page = true;
        for (std::size_t index = 0; index < jd9365.init_sequence.count; ++index)
        {
            const auto &entry = jd9365.init_sequence.commands[index];
            const void *data = entry.data;
            std::size_t data_bytes = entry.data_bytes;
            if (on_user_page && entry.data_bytes > 0U)
            {
                if (entry.command == LCD_CMD_MADCTL)
                    jd9365.madctl = static_cast<const std::uint8_t *>(entry.data)[0];
                else if (entry.command == LCD_CMD_COLMOD)
                {
                    // Keep the configured depth even if the board table contains COLMOD.
                    data = &jd9365.colmod;
                    data_bytes = 1;
                }
            }

            error = send_init_command(
                entry.command,
                data,
                data_bytes);
            if (error != ESP_OK)
                return error;
            if (entry.delay_ms > 0U)
                vTaskDelay(pdMS_TO_TICKS(entry.delay_ms));

            if (entry.command == kPageCommand && entry.data_bytes > 0U)
            {
                on_user_page =
                    static_cast<const std::uint8_t *>(entry.data)[0] == kUserPage;
            }
        }

        return send_init_command(kPageCommand, user_page, sizeof(user_page));
    }

    esp_err_t stopDpiPanelForDeletion(Jd9365Panel &jd9365)
    {
        auto *dpi = reinterpret_cast<DpiPanelState *>(jd9365.dpi_panel);
        if (dpi == nullptr || dpi->dma_channel == nullptr)
            return ESP_OK;

        int channel_id{};
        esp_err_t error = dw_gdma_channel_get_id(dpi->dma_channel, &channel_id);
        if (error != ESP_OK)
            return error;

        // IDF's frame-done callback immediately enables the channel again.
        // Remove it before requesting a stop, otherwise it can race teardown.
        dw_gdma_event_callbacks_t callbacks{};
        error = dw_gdma_channel_register_event_callbacks(dpi->dma_channel, &callbacks, nullptr);
        if (error != ESP_OK)
            return error;
        if (dpi->bridge_interrupt != nullptr)
        {
            error = esp_intr_disable(dpi->bridge_interrupt);
            if (error != ESP_OK)
                return error;
        }

        error = dw_gdma_channel_suspend_ctrl(dpi->dma_channel, true);
        if (error == ESP_OK)
            error = dw_gdma_channel_enable_ctrl(dpi->dma_channel, false);
        if (error != ESP_OK)
            return error;

        // Disabling is asynchronous. Keep the bridge alive until outstanding
        // AXI writes drain; never free descriptors or recycle a live channel.
        // Other users (e.g. CSI) keep the shared controller out of reset, so
        // allocating this channel again does not clear its hardware state.
        auto *dma = DW_GDMA_LL_GET_HW(0);
        const std::uint32_t channel_mask = std::uint32_t{1} << channel_id;
        constexpr unsigned kStopPollCount = 100;
        for (unsigned poll = 0; poll < kStopPollCount; ++poll)
        {
            if ((dma->chen0.val & channel_mask) == 0U)
            {
                PDL_LOGI("JD9365 DMA channel %d stopped before panel deletion", channel_id);
                return ESP_OK;
            }
            vTaskDelay(1);
        }
        PDL_LOGE("JD9365 DMA channel %d did not stop; retaining panel resources", channel_id);
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t deletePanel(esp_lcd_panel_t *panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;

        auto *jd9365 = static_cast<Jd9365Panel *>(panel->user_data);
        esp_err_t error = stopDpiPanelForDeletion(*jd9365);
        if (error != ESP_OK)
            return error;
        error = jd9365->dpi_delete(panel);
        if (error != ESP_OK)
            return error;

        if (jd9365->reset_gpio != GPIO_NUM_NC)
            gpio_reset_pin(jd9365->reset_gpio);
        delete jd9365;
        return ESP_OK;
    }

    esp_err_t initializePanel(esp_lcd_panel_t *panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;

        auto &jd9365 = *static_cast<Jd9365Panel *>(panel->user_data);
        esp_err_t error = sendConfiguration(jd9365, false);
        if (error != ESP_OK)
        {
            PDL_LOGE("JD9365 initialization command failed: 0x%X", error);
            return error;
        }
        return jd9365.dpi_initialize(panel);
    }

    void resetDpiBridgeState(
        dsi_brg_dev_t *bridge,
        const DpiPanelState &dpi)
    {
        mipi_dsi_brg_ll_clear_interrupt_status(
            bridge,
            MIPI_DSI_BRG_LL_EVENT_UNDERRUN | MIPI_DSI_BRG_LL_EVENT_VSYNC);
        mipi_dsi_brg_ll_credit_reset(bridge);
        mipi_dsi_brg_ll_set_num_pixel_bits(
            bridge,
            dpi.h_pixels * dpi.v_pixels * dpi.bits_per_pixel);
    }

    esp_err_t waitForDsiCommandIdle(dsi_host_dev_t *host)
    {
        // DBI tx_param queues a packet and returns before the DSI host has
        // shifted it onto the lanes.  Do not start video DMA while the last
        // resume command is still in that FIFO; otherwise its header/payload
        // can be interleaved with the first long video packet and the panel
        // loses byte/frame alignment.
        constexpr int kPollCount = 200;
        for (int poll = 0; poll < kPollCount; ++poll)
        {
            if (mipi_dsi_host_ll_gen_is_write_fifo_empty(host) &&
                mipi_dsi_host_ll_gen_is_cmd_fifo_empty(host))
                return ESP_OK;
            vTaskDelay(pdMS_TO_TICKS(1));
        }
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t suspendDpiPanel(Jd9365Panel &jd9365)
    {
        if (jd9365.dpi_panel == nullptr)
            return ESP_ERR_INVALID_STATE;

        auto *dpi = reinterpret_cast<DpiPanelState *>(jd9365.dpi_panel);
        if (dpi->dma_channel == nullptr || dpi->link_lists[0] == nullptr)
            return ESP_ERR_INVALID_STATE;

        auto *host = MIPI_DSI_LL_GET_HOST(0);
        auto *bridge = MIPI_DSI_LL_GET_BRG(0);
        if (host == nullptr || bridge == nullptr)
            return ESP_ERR_INVALID_STATE;

        esp_err_t first_error = ESP_OK;

        // LVGL waits for the refresh callback before calling this function.
        // Commit DPI disable first, then stop the DMA channel so no new
        // external-memory burst can be issued while light sleep powers down
        // the cache/PSRAM access path.
        mipi_dsi_brg_ll_enable_dpi_output(bridge, false);
        mipi_dsi_brg_ll_update_dpi_config(bridge);
        mipi_dsi_host_ll_enable_video_mode(host, false);
        mipi_dsi_host_ll_set_clock_lane_state(
            host, MIPI_DSI_LL_CLOCK_LANE_STATE_LP);

        if (const esp_err_t error =
                dw_gdma_channel_suspend_ctrl(dpi->dma_channel, true);
            first_error == ESP_OK && error != ESP_OK)
            first_error = error;
        if (const esp_err_t error =
                dw_gdma_channel_enable_ctrl(dpi->dma_channel, false);
            first_error == ESP_OK && error != ESP_OK)
            first_error = error;

        resetDpiBridgeState(bridge, *dpi);
        mipi_dsi_brg_ll_enable_interrupt(
            bridge, MIPI_DSI_BRG_LL_EVENT_UNDERRUN, false);
        mipi_dsi_brg_ll_enable(bridge, false);
        return first_error;
    }

    esp_err_t resumeDpiPanel(Jd9365Panel &jd9365)
    {
        if (jd9365.dpi_panel == nullptr)
            return ESP_ERR_INVALID_STATE;

        auto *dpi = reinterpret_cast<DpiPanelState *>(jd9365.dpi_panel);
        if (dpi->dma_channel == nullptr || dpi->link_lists[0] == nullptr)
            return ESP_ERR_INVALID_STATE;

        auto *host = MIPI_DSI_LL_GET_HOST(0);
        auto *bridge = MIPI_DSI_LL_GET_BRG(0);
        if (host == nullptr || bridge == nullptr)
            return ESP_ERR_INVALID_STATE;

        // Bring back only the command path first. DPI remains disabled while
        // the panel is reset and configured, so no command can race a video
        // packet and no panel read is needed on the resume path.
        mipi_dsi_brg_ll_enable(bridge, true);
        mipi_dsi_brg_ll_enable_dpi_output(bridge, false);
        mipi_dsi_brg_ll_update_dpi_config(bridge);
        mipi_dsi_host_ll_enable_video_mode(host, false);
        mipi_dsi_host_ll_set_clock_lane_state(
            host, MIPI_DSI_LL_CLOCK_LANE_STATE_AUTO);
        // Reapply the DPI-side format/control bits as well.  Light sleep
        // keeps most registers, but restoring the complete stream setup
        // avoids depending on retention of the host/bridge shadow state.
        mipi_dsi_host_ll_dpi_set_vcid(host, dpi->virtual_channel);
        mipi_dsi_host_ll_dpi_set_color_coding(
            host, dpi->output_color_format, 0);
        mipi_dsi_host_ll_dpi_enable_frame_ack(host, true);
        mipi_dsi_brg_ll_set_input_color_format(
            bridge, dpi->input_color_format);
        mipi_dsi_brg_ll_set_output_color_format(
            bridge, dpi->output_color_format, 0);
        mipi_dsi_brg_ll_set_flow_controller(
            bridge, MIPI_DSI_LL_FLOW_CONTROLLER_DMA);
        mipi_dsi_brg_ll_set_multi_block_number(bridge, 1);
        mipi_dsi_brg_ll_set_burst_len(bridge, 256);
        mipi_dsi_brg_ll_set_empty_threshold(bridge, 1024 - 256);
        mipi_dsi_brg_ll_set_underrun_discard_count(
            bridge, dpi->h_pixels);
        resetDpiBridgeState(bridge, *dpi);

        // The panel remains powered during backlight-only sleep. Replaying
        // SWRESET and the full vendor table here would reset its scan/GRAM
        // state and can produce shifted or colour-corrupted frames. Restore
        // only the write-only receiver/stream commands instead.
        esp_err_t error = resynchronizeJd9365Receiver(jd9365);
        if (error == ESP_OK)
            error = waitForDsiCommandIdle(host);
        if (error != ESP_OK)
        {
            mipi_dsi_brg_ll_enable(bridge, false);
            return error;
        }

        // The channel was disabled before sleep. Reapply the existing link
        // list while it is disabled and always restart from a complete frame.
        dpi->cur_fb_index = 0;
        error = dw_gdma_channel_enable_ctrl(dpi->dma_channel, false);
        if (error == ESP_OK)
            error = dw_gdma_channel_use_link_list(
                dpi->dma_channel,
                dpi->link_lists[0]);
        if (error == ESP_OK)
            error = dw_gdma_channel_suspend_ctrl(dpi->dma_channel, false);
        if (error == ESP_OK)
            error = dw_gdma_channel_enable_ctrl(dpi->dma_channel, true);
        if (error != ESP_OK)
        {
            mipi_dsi_brg_ll_enable(bridge, false);
            return error;
        }

        mipi_dsi_host_ll_enable_video_mode(host, true);
        mipi_dsi_host_ll_set_clock_lane_state(
            host, MIPI_DSI_LL_CLOCK_LANE_STATE_AUTO);
        mipi_dsi_brg_ll_enable_dpi_output(bridge, true);
        mipi_dsi_brg_ll_update_dpi_config(bridge);
        mipi_dsi_brg_ll_enable_interrupt(
            bridge, MIPI_DSI_BRG_LL_EVENT_UNDERRUN, true);
        mipi_dsi_brg_ll_enable_interrupt(
            bridge, MIPI_DSI_BRG_LL_EVENT_VSYNC, true);
        return ESP_OK;
    }

    esp_err_t resetJd9365Controller(Jd9365Panel &jd9365)
    {
        if (jd9365.reset_gpio != GPIO_NUM_NC)
        {
            const int active = jd9365.reset_active_high ? 1 : 0;
            gpio_set_level(jd9365.reset_gpio, !active);
            vTaskDelay(pdMS_TO_TICKS(5));
            gpio_set_level(jd9365.reset_gpio, active);
            vTaskDelay(pdMS_TO_TICKS(10));
            gpio_set_level(jd9365.reset_gpio, !active);
            vTaskDelay(pdMS_TO_TICKS(120));
            return ESP_OK;
        }

        const esp_err_t error = sendCommand(jd9365.io, LCD_CMD_SWRESET, nullptr, 0);
        if (error == ESP_OK)
            vTaskDelay(pdMS_TO_TICKS(120));
        return error;
    }

    esp_err_t resynchronizeJd9365Receiver(Jd9365Panel &jd9365)
    {
        std::uint8_t lane_value{};
        esp_err_t error = laneCommand(jd9365.lane_count, lane_value);
        if (error != ESP_OK)
            return error;

        const std::uint8_t user_page[]{kUserPage};
        error = sendCommand(
            jd9365.io, kPageCommand, user_page, sizeof(user_page));
        if (error == ESP_OK)
            error = sendCommand(
                jd9365.io, LCD_CMD_MADCTL, &jd9365.madctl, 1);
        if (error == ESP_OK)
            error = sendCommand(
                jd9365.io, LCD_CMD_COLMOD, &jd9365.colmod, 1);
        if (error == ESP_OK)
            error = sendCommand(
                jd9365.io, kDsiInterfaceCommand, &lane_value, 1);
        if (error == ESP_OK)
            error = sendCommand(jd9365.io, 0x35, nullptr, 0);
        if (error == ESP_OK)
            error = sendCommand(jd9365.io, LCD_CMD_SLPOUT, nullptr, 0);
        if (error == ESP_OK)
            vTaskDelay(pdMS_TO_TICKS(120));
        if (error == ESP_OK)
            error = sendCommand(jd9365.io, LCD_CMD_DISPON, nullptr, 0);
        if (error == ESP_OK)
            vTaskDelay(pdMS_TO_TICKS(10));
        return error;
    }

    esp_err_t resetPanel(esp_lcd_panel_t *panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        return resetJd9365Controller(
            *static_cast<Jd9365Panel *>(panel->user_data));
    }

    esp_err_t invertColor(esp_lcd_panel_t *panel, bool inverted)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        auto &jd9365 = *static_cast<Jd9365Panel *>(panel->user_data);
        return sendCommand(
            jd9365.io,
            inverted ? LCD_CMD_INVON : LCD_CMD_INVOFF,
            nullptr,
            0);
    }

    esp_err_t mirrorPanel(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;

        auto &jd9365 = *static_cast<Jd9365Panel *>(panel->user_data);
        std::uint8_t value = jd9365.madctl;
        value = mirror_x ? static_cast<std::uint8_t>(value | kGateScanBit)
                         : static_cast<std::uint8_t>(value & ~kGateScanBit);
        value = mirror_y ? static_cast<std::uint8_t>(value | kSourceScanBit)
                         : static_cast<std::uint8_t>(value & ~kSourceScanBit);

        const esp_err_t error = sendCommand(
            jd9365.io, LCD_CMD_MADCTL, &value, sizeof(value));
        if (error == ESP_OK)
            jd9365.madctl = value;
        return error;
    }

    esp_err_t setDisplayEnabled(esp_lcd_panel_t *panel, bool enabled)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        auto &jd9365 = *static_cast<Jd9365Panel *>(panel->user_data);
        return sendCommand(
            jd9365.io,
            enabled ? LCD_CMD_DISPON : LCD_CMD_DISPOFF,
            nullptr,
            0);
    }

    esp_err_t setSleep(esp_lcd_panel_t *panel, bool sleep)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        auto &jd9365 = *static_cast<Jd9365Panel *>(panel->user_data);
        const esp_err_t error = sendCommand(
            jd9365.io,
            sleep ? LCD_CMD_SLPIN : LCD_CMD_SLPOUT,
            nullptr,
            0);
        if (error == ESP_OK)
            vTaskDelay(pdMS_TO_TICKS(120));
        return error;
    }
}

namespace pdl::display
{
    esp_err_t newJd9365Panel(
        esp_lcd_panel_io_handle_t io,
        const Jd9365Config &config,
        esp_lcd_panel_handle_t *out_panel)
    {
        if (io == nullptr || config.dsi_bus == nullptr ||
            config.dpi_config == nullptr || out_panel == nullptr ||
            config.reset_gpio < GPIO_NUM_NC ||
            (config.reset_gpio != GPIO_NUM_NC &&
             !GPIO_IS_VALID_OUTPUT_GPIO(config.reset_gpio)))
        {
            return ESP_ERR_INVALID_ARG;
        }
        *out_panel = nullptr;

        std::uint8_t colmod{};
        esp_err_t error = colorModeForBits(config.bits_per_pixel, colmod);
        if (error != ESP_OK)
            return error;
        std::uint8_t ignored_lane_value{};
        error = laneCommand(config.lane_count, ignored_lane_value);
        if (error != ESP_OK)
            return error;

        Jd9365InitSequence sequence = config.init_sequence;
        if (sequence.commands == nullptr && sequence.count == 0U)
            sequence = jd9365BoardInitSequence();
        if (!isValidSequence(sequence))
            return ESP_ERR_INVALID_ARG;
        if (sequence.count == 0U)
        {
            PDL_LOGW(
                "JD9365 board initialization sequence is empty; "
                "only controller-independent commands will be sent");
        }

        auto *jd9365 = new (std::nothrow) Jd9365Panel{};
        if (jd9365 == nullptr)
            return ESP_ERR_NO_MEM;

        switch (config.color_order)
        {
        case LCD_RGB_ELEMENT_ORDER_RGB:
            jd9365->madctl = 0;
            break;
        case LCD_RGB_ELEMENT_ORDER_BGR:
            jd9365->madctl = LCD_CMD_BGR_BIT;
            break;
        default:
            delete jd9365;
            return ESP_ERR_NOT_SUPPORTED;
        }

        if (config.reset_gpio != GPIO_NUM_NC)
        {
            gpio_config_t reset_config{};
            reset_config.pin_bit_mask = std::uint64_t{1} << config.reset_gpio;
            reset_config.mode = GPIO_MODE_OUTPUT;
            error = gpio_config(&reset_config);
            if (error != ESP_OK)
            {
                delete jd9365;
                return error;
            }
            gpio_set_level(config.reset_gpio, config.reset_active_high ? 0 : 1);
        }

        esp_lcd_panel_handle_t panel{};
        error = esp_lcd_new_panel_dpi(config.dsi_bus, config.dpi_config, &panel);
        if (error != ESP_OK)
        {
            if (config.reset_gpio != GPIO_NUM_NC)
                gpio_reset_pin(config.reset_gpio);
            delete jd9365;
            return error;
        }

        jd9365->io = io;
        jd9365->reset_gpio = config.reset_gpio;
        jd9365->init_sequence = sequence;
        jd9365->colmod = colmod;
        jd9365->lane_count = config.lane_count;
        jd9365->reset_active_high = config.reset_active_high;
        jd9365->read_display_id = config.read_display_id;
        jd9365->dpi_delete = panel->del;
        jd9365->dpi_initialize = panel->init;
        jd9365->dpi_panel = panel;

        panel->del = deletePanel;
        panel->init = initializePanel;
        panel->reset = resetPanel;
        panel->invert_color = invertColor;
        panel->mirror = mirrorPanel;
        panel->disp_on_off = setDisplayEnabled;
        panel->disp_sleep = setSleep;
        panel->user_data = jd9365;
        *out_panel = panel;
        return ESP_OK;
    }

    esp_err_t suspendJd9365Panel(esp_lcd_panel_handle_t panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        return suspendDpiPanel(
            *static_cast<Jd9365Panel *>(panel->user_data));
    }

    esp_err_t resumeJd9365Panel(esp_lcd_panel_handle_t panel)
    {
        if (panel == nullptr || panel->user_data == nullptr)
            return ESP_ERR_INVALID_ARG;
        return resumeDpiPanel(
            *static_cast<Jd9365Panel *>(panel->user_data));
    }
}
