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

namespace pdl::sensor::qmc6309_registers
{
inline constexpr std::uint8_t chip_id = 0x00;
inline constexpr std::uint8_t data_x_lsb = 0x01;
inline constexpr std::uint8_t status = 0x09;
inline constexpr std::uint8_t command_1 = 0x0A;
inline constexpr std::uint8_t command_2 = 0x0B;
inline constexpr std::uint8_t self_test_control = 0x0E;
inline constexpr std::uint8_t self_test_x = 0x13;

inline constexpr std::uint8_t status_data_ready = 0x01;
inline constexpr std::uint8_t status_overflow = 0x02;
inline constexpr std::uint8_t status_self_test_ready = 0x04;
inline constexpr std::uint8_t status_nvm_ready = 0x08;
inline constexpr std::uint8_t status_nvm_load_done = 0x10;

inline constexpr std::uint8_t command_1_mode_mask = 0x03;
inline constexpr std::uint8_t command_1_oversampling_mask = 0x18;
inline constexpr std::uint8_t command_1_output_data_rate_mask = 0x70;
inline constexpr std::uint8_t command_1_low_pass_filter_mask = 0xE0;
inline constexpr std::uint8_t command_2_set_reset_mask = 0x03;
inline constexpr std::uint8_t command_2_range_mask = 0x0C;
inline constexpr std::uint8_t command_2_software_reset = 0x80;
inline constexpr std::uint8_t self_test_command = 0x80;
}
