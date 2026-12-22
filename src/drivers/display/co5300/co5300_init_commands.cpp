/*
 * SPDX-FileCopyrightText: 2025 KODE DIY, SL
 * SPDX-License-Identifier: Apache-2.0
 *
 * Initialization table adapted from the supplied esp_lcd_co5300.c reference.
 */
#include <pdl/drivers/display/co5300/co5300_init_commands.hpp>

namespace pdl::display
{
    namespace
    {
constexpr Co5300InitCommand kDefaultCommands[]{
    // The 480x480 module requires the command/password page sequence before
    // programming the QSPI and display registers. The 480x480 panel uses no
    // column offset, so the active columns are 0..479.
    {0xFE, {0x20}, 1, 0},
    {0xF4, {0x5A}, 1, 0},
    {0xF5, {0x59}, 1, 0},
    {0xFE, {0x20}, 1, 0},
    {0xF4, {0xA5}, 1, 0},
    {0xF5, {0xA5}, 1, 0},
    {0xFE, {0x00}, 1, 0},
    // The panel module is wired BGR. The wrapper replaces this command's
    // BGR bit from Co5300Config::color_order.
    {0x36, {0x00}, 1, 0},
    {0xC4, {0x80}, 1, 0},
    {0x3A, {0x55}, 1, 0},
    {0x35, {0x00}, 1, 0},
    {0x53, {0x20}, 1, 0},
    {0x63, {0xFF}, 1, 0},
    {0x2A, {0x00, 0x00, 0x01, 0xDF}, 4, 0},
    {0x2B, {0x00, 0x00, 0x01, 0xDF}, 4, 0},
    {0x11, {}, 0, 120},
    {0x29, {}, 0, 70},
};
        constexpr auto kDefaultSequence = makeCo5300InitSequence(kDefaultCommands);
    }

    const Co5300InitSequence &co5300DefaultInitSequence() noexcept
    {
        return kDefaultSequence;
    }
}
