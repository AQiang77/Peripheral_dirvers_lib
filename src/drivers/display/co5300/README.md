# CO5300 QSPI panel

`newCo5300Panel()` is an ESP-IDF panel-framework wrapper for a CO5300
controller connected through `esp_lcd_panel_io_spi` in quad mode. The panel IO
configuration must use a 32-bit command field and the CO5300 command opcodes:

- command/parameter transfer: `(0x02 << 24) | (command << 8)`;
- color transfer: `(0x32 << 24) | (0x2C << 8)`.

The wrapper supports RGB565 and RGB666. RGB666 uses 24 bits on the wire for
each pixel even though the panel's DCS `COLMOD` value is `0x66`. `swap_xy`
returns `ESP_ERR_NOT_SUPPORTED`, matching the supplied reference driver; use
the panel's MADCTL orientation and the BSP's coordinate mapping instead.

The supplied source provides no display-ID value or verified data-sheet
revision, so initialization does not perform an invented ID check. The
`co5300DefaultInitSequence()` table is copied from `D:/Downloads/esp_lcd_co5300.c`:
it programs a 16-bit format, a 410 x 502 address range (columns 22..431 and
rows 0..501), and brightness/contrast defaults. Treat it as a module profile;
provide another sequence for a different panel. Power, backlight, SPI bus,
QSPI GPIOs, reset ownership, and the framebuffer lifetime remain with the BSP.

Reset and initialization are separate calls:

```cpp
pdl::display::Co5300Config config{};
config.init_sequence = pdl::display::co5300DefaultInitSequence();
config.reset_gpio = LCD_RST;

esp_lcd_panel_handle_t panel{};
ESP_ERROR_CHECK(pdl::display::newCo5300Panel(io, config, &panel));
ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
```

Delete the panel before deleting its IO handle or SPI bus. No unit-test harness
or CO5300 hardware was present in this checkout; validation is limited to
cross-compiling the new sources with the project's ESP-IDF compile flags.
