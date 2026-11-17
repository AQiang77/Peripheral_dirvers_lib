# ST7796 MIPI-DSI display driver

`pdl::display::newSt7796Panel()` wraps the ESP-IDF DPI panel using DBI
commands over MIPI DSI. It returns the original DPI handle, so framebuffer
access, bitmap drawing and DPI event callbacks still use ESP-IDF APIs.
This is a platform-specific framework extension, following the library's
other display wrappers. It does not implement SPI or I80.

The caller owns the DSI bus, DBI IO, PHY power, backlight and video timing.
An optional reset GPIO is configured and released by the wrapper; with
`GPIO_NUM_NC`, `esp_lcd_panel_reset()` sends software reset (`0x01`). The
hardware reset pulse is 10 ms, followed by 120 ms recovery; software reset
also waits 120 ms. Nonzero delays round up to FreeRTOS ticks.

Supply a nonempty `St7796InitSequence`. Command arrays must outlive the panel.
No board-specific table is selected automatically. The opt-in
`st7796TConnection222x480InitSequence()` profile comes from the previous
T-Connection-P4-Pro PlatformIO project. It selects columns 49..270 and
rows 0..479 (222x480). Its inversion, gamma, orientation and timing are
module-specific. `bits_per_pixel` controls every COLMOD write, including
entries in the table; `color_order` controls the MADCTL BGR bit while
retaining the table's scan orientation. Subsequent mirror/axis operations
preserve those other MADCTL bits and commit cached state only after success.

Create, reset and initialize once. Repeated initialization or reset after
successful initialization returns `ESP_ERR_INVALID_STATE`, avoiding a second
start of the DPI DMA stream. On command failure before DPI startup, the
panel can be reset and initialization retried, or deleted. Operations on one
panel must be serialized by the caller. `swap_xy` sends the controller MV bit;
framebuffer dimensions and application coordinates remain caller concerns.
Sleep/resume and controller ID reads are not added by this port.

## ESP-IDF 5.5 example

Enable the module supply and acquire the board's DSI PHY LDO (3, 2500 mV)
before this code, keeping the LDO handle alive until after bus deletion.
The board reference uses one DSI lane at 480 Mbps. Keep backlight off until
initialization and the first valid frame are ready.

```cpp
#include <esp_check.h>
#include <esp_lcd_panel_ops.h>
#include <pdl/drivers/display/st7796/st7796.hpp>

// Board-specific setup; keep this in the BSP/application.
esp_lcd_dsi_bus_config_t bus_config{};
bus_config.bus_id = 0;
bus_config.num_data_lanes = 1;
bus_config.phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT;
bus_config.lane_bit_rate_mbps = 480;
esp_lcd_dsi_bus_handle_t bus{};
ESP_ERROR_CHECK(esp_lcd_new_dsi_bus(&bus_config, &bus));

esp_lcd_dbi_io_config_t io_config{};
io_config.virtual_channel = 0;
io_config.lcd_cmd_bits = 8;
io_config.lcd_param_bits = 8;
esp_lcd_panel_io_handle_t io{};
ESP_ERROR_CHECK(esp_lcd_new_panel_io_dbi(bus, &io_config, &io));

esp_lcd_dpi_panel_config_t dpi{};
dpi.virtual_channel = 0;
dpi.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
dpi.dpi_clock_freq_mhz = 10;
dpi.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB888;
dpi.num_fbs = 1;
dpi.video_timing.h_size = 222;
dpi.video_timing.v_size = 480;
dpi.video_timing.hsync_pulse_width = 40;
dpi.video_timing.hsync_back_porch = 50;
dpi.video_timing.hsync_front_porch = 38;
dpi.video_timing.vsync_pulse_width = 4;
dpi.video_timing.vsync_back_porch = 4;
dpi.video_timing.vsync_front_porch = 8;

pdl::display::St7796Config config{};
config.dsi_bus = bus;
config.dpi_config = &dpi;
config.init_sequence = pdl::display::st7796TConnection222x480InitSequence();
config.color_order = LCD_RGB_ELEMENT_ORDER_BGR;
config.bits_per_pixel = 24;
// Board LCD_RST_IO is -1, so leave reset_gpio as GPIO_NUM_NC.
esp_lcd_panel_handle_t panel{};
ESP_ERROR_CHECK(pdl::display::newSt7796Panel(io, config, &panel));
ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
// Draw via esp_lcd_panel_draw_bitmap(), checking its return value.

// On shutdown, stop application rendering and backlight before teardown.
ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, false));
ESP_ERROR_CHECK(esp_lcd_panel_del(panel));
ESP_ERROR_CHECK(esp_lcd_panel_io_del(io));
ESP_ERROR_CHECK(esp_lcd_del_dsi_bus(bus));
// Now release the board's PHY LDO and panel power.
```

## Evidence and limitations

The supplied `esp_lcd_st7796.c/.h` provide the dispatcher and public vendor
configuration, but omit `esp_lcd_st7796_interface.h` and the MIPI implementation.
Protocol and module bytes were taken from
`T-Connection-P4-Pro-Host/lib/ESP32_Display_Panel/src/drivers/lcd/port/esp_lcd_st7796_mipi.c`
in the existing sibling PlatformIO project. Board timing comes from its
`include/config.h`. No datasheet revision or expected controller ID was supplied;
no speculative ID check or lane-selection register has been added. DSI lane
count is configured by the caller when creating the bus.

The reference's `0xB9` entry declares three bytes for a two-byte buffer
`{0x02, 0xE0}`. This profile sends exactly those two bytes to avoid reading
past the source array. The required payload length still needs confirmation
against the module vendor specification or hardware. Other module bytes,
command order and delays are retained; runtime COLMOD/MADCTL overrides follow
the configuration policy above. In particular, the reference's early RGB565
and final RGB888 COLMOD writes use the configured depth consistently.

No unit-test target exists in this checkout. Building verifies SDK integration;
panel timing, the B9 correction, scan orientation and reliable active-stream
teardown still require hardware testing. DPI resources are released through
the SDK's panel deletion function; this wrapper adds no private DMA workaround.
