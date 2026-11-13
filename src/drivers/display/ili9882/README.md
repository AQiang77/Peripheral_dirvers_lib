# ILI9882 display driver

The driver wraps the ESP-IDF MIPI-DSI DPI panel and keeps the HD0549S001
initialization table in `ili9882_init_commands.cpp`. The command table is
owned by the library, while the DSI bus, DBI IO, DPI timing, and reset GPIO
remain owned by the board.

`Ili9882Config::read_display_id` defaults to `false`. The optional DCS ID read
(`0x04`) can hang in ESP-IDF 5.5's RX FIFO wait when the module does not respond.
Normal initialization sends the vendor commands without requiring an ID read.

`Ili9882State` exposes three explicit power states:

- `working`: `SLPOUT` followed by `DISPON`.
- `sleeping`: `DISPOFF` followed by `SLPIN`.
- `low_power`: DCS idle mode (`0x39`) while keeping the panel powered.

Use `setPanelState()` for transitions and `panelState()` to inspect the last
successful state. The same transitions are used by the ESP-IDF
`disp_on_off` and `disp_sleep` callbacks.
