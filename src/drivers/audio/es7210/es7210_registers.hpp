/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace pdl::audio::es7210_registers
{
inline constexpr std::uint8_t reset = 0x00;
inline constexpr std::uint8_t clock_off = 0x01;
inline constexpr std::uint8_t main_clock = 0x02;
inline constexpr std::uint8_t master_clock = 0x03;
inline constexpr std::uint8_t lrck_divider_high = 0x04;
inline constexpr std::uint8_t lrck_divider_low = 0x05;
inline constexpr std::uint8_t power_down = 0x06;
inline constexpr std::uint8_t oversampling_ratio = 0x07;
inline constexpr std::uint8_t mode_config = 0x08;
inline constexpr std::uint8_t time_control_0 = 0x09;
inline constexpr std::uint8_t time_control_1 = 0x0A;
inline constexpr std::uint8_t serial_interface_1 = 0x11;
inline constexpr std::uint8_t serial_interface_2 = 0x12;
inline constexpr std::uint8_t adc_automute = 0x13;
inline constexpr std::uint8_t adc34_mute_range = 0x14;
inline constexpr std::uint8_t adc12_mute_range = 0x15;
inline constexpr std::uint8_t adc34_hpf_2 = 0x20;
inline constexpr std::uint8_t adc34_hpf_1 = 0x21;
inline constexpr std::uint8_t adc12_hpf_1 = 0x22;
inline constexpr std::uint8_t adc12_hpf_2 = 0x23;
inline constexpr std::uint8_t analog = 0x40;
inline constexpr std::uint8_t mic12_bias = 0x41;
inline constexpr std::uint8_t mic34_bias = 0x42;
inline constexpr std::uint8_t mic1_gain = 0x43;
inline constexpr std::uint8_t mic2_gain = 0x44;
inline constexpr std::uint8_t mic3_gain = 0x45;
inline constexpr std::uint8_t mic4_gain = 0x46;
inline constexpr std::uint8_t mic1_power = 0x47;
inline constexpr std::uint8_t mic2_power = 0x48;
inline constexpr std::uint8_t mic3_power = 0x49;
inline constexpr std::uint8_t mic4_power = 0x4A;
inline constexpr std::uint8_t mic12_power = 0x4B;
inline constexpr std::uint8_t mic34_power = 0x4C;

inline constexpr std::uint8_t master_mode_mask = 0x01;
inline constexpr std::uint8_t mclk_source_mask = 0x80;
inline constexpr std::uint8_t word_length_mask = 0xE0;
inline constexpr std::uint8_t serial_format_mask = 0x13;
inline constexpr std::uint8_t mute_mask = 0x03;
inline constexpr std::uint8_t microphone_enable_mask = 0x10;
inline constexpr std::uint8_t microphone_gain_mask = 0x0F;
}
