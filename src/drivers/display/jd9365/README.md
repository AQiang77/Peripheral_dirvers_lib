# JD9365 driver layout

The implementation is split by responsibility:

- `jd9365.cpp` owns the ESP-IDF panel wrapper and controller-independent
  behavior.
- `jd9365_init_commands.cpp` provides the built-in JD9365 initialization sequence.
- Public types and the factory API are under
  `include/pdl/drivers/display/jd9365`.

## Panel command sequence

The built-in sequence is available through `jd9365BoardInitSequence()`. A board
package may provide a different sequence and assign it to
`Jd9365Config::init_sequence`. Keep every payload and the command array at
static storage duration:

```cpp
#include <esp_lcd_panel_commands.h>
#include <pdl/drivers/display/jd9365/jd9365_init_commands.hpp>

namespace my_board
{
namespace
{
constexpr std::uint8_t page1[]{0x01};
constexpr std::uint8_t register_b0[]{0x12, 0x34};

constexpr pdl::display::Jd9365InitCommand commands[]{
    {0xE0, page1, sizeof(page1), 0},
    {0xB0, register_b0, sizeof(register_b0), 0},
    {LCD_CMD_SLPOUT, nullptr, 0, 120},
    {LCD_CMD_DISPON, nullptr, 0, 20},
};

constexpr auto board_sequence =
    pdl::display::makeJd9365InitSequence(commands);
}

const pdl::display::Jd9365InitSequence &jd9365InitSequence() noexcept
{
    return board_sequence;
}
}
```

The T-Panel-P4 Standard IVO sequence is included in the generic driver's
built-in sequence and is available through `jd9365BoardInitSequence()`.

## Create the panel

Create the DSI bus and DBI command IO first, then pass the bus and DPI timing to
the JD9365 factory:

```cpp
pdl::display::Jd9365Config config{};
config.dsi_bus = dsi_bus;
config.dpi_config = &dpi_config;
config.init_sequence = my_board::jd9365InitSequence();
config.reset_gpio = GPIO_NUM_NC;
config.lane_count = 2;
config.bits_per_pixel = 24;

esp_lcd_panel_handle_t panel{};
ESP_ERROR_CHECK(pdl::display::newJd9365Panel(dbi_io, config, &panel));
ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
```

Set `config.init_sequence` to a different static sequence when one firmware
supports multiple JD9365 panel modules. Set `read_display_id` to `false` only
for modules whose DSI command channel cannot return command `0x04`.
