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
    {0x11, {}, 0, 120},
    {0x34, {}, 1, 0},
    {0xFE, {}, 1, 0},
    {0xC4, {0x80}, 1, 0},
    {0x3A, {0x55}, 1, 0},
    {0x53, {0x20}, 1, 0},
    {0x63, {0xFF}, 1, 0},
    {0x2A, {0x00, 0x16, 0x01, 0xAF}, 4, 0},
    {0x2B, {0x00, 0x00, 0x01, 0xF5}, 4, 0},
    {0x29, {}, 0, 0},
    {0x51, {0xFF}, 1, 0},
    {0x58, {}, 1, 0},
    {0x00, {}, 0, 10},
};
constexpr auto kDefaultSequence = makeCo5300InitSequence(kDefaultCommands);
}

const Co5300InitSequence &co5300DefaultInitSequence() noexcept
{
    return kDefaultSequence;
}
}
