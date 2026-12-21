/**
 * MIT License
 *
 * Copyright (c) 2026 Lewis He
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#pragma once

#include <cstdint>

namespace pdl::sensor::qmi8658c_registers
{
inline constexpr std::uint8_t who_am_i = 0x00;
inline constexpr std::uint8_t revision = 0x01;
inline constexpr std::uint8_t control_1 = 0x02;
inline constexpr std::uint8_t control_2 = 0x03;
inline constexpr std::uint8_t control_3 = 0x04;
inline constexpr std::uint8_t control_7 = 0x08;
inline constexpr std::uint8_t status_0 = 0x2E;
inline constexpr std::uint8_t temperature_lsb = 0x33;
inline constexpr std::uint8_t reset_result = 0x4D;
inline constexpr std::uint8_t reset = 0x60;

inline constexpr std::uint8_t control_1_oscillator_disable = 0x01;
inline constexpr std::uint8_t control_1_address_auto_increment = 0x40;
inline constexpr std::uint8_t control_1_int2_enable = 0x10;
inline constexpr std::uint8_t control_1_initialization_mask =
    control_1_address_auto_increment | control_1_int2_enable |
    control_1_oscillator_disable;
inline constexpr std::uint8_t control_1_initialization_value =
    control_1_address_auto_increment | control_1_int2_enable;
inline constexpr std::uint8_t control_2_config_mask = 0x7F;
inline constexpr std::uint8_t control_3_config_mask = 0x7F;
inline constexpr std::uint8_t control_7_mode_mask = 0x03;
inline constexpr std::uint8_t control_7_sync_sample = 0x80;
inline constexpr std::uint8_t control_7_config_mask =
    control_7_mode_mask | control_7_sync_sample;
inline constexpr std::uint8_t status_0_accelerometer_ready = 0x01;
inline constexpr std::uint8_t status_0_gyroscope_ready = 0x02;
inline constexpr std::uint8_t reset_command = 0xB0;
inline constexpr std::uint8_t reset_done = 0x80;
}
