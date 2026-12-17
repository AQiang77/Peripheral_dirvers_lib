/*
 * SPDX-FileCopyrightText: 2026 OpenAI
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace pdl::audio::es8311_registers
{
inline constexpr std::uint8_t reset = 0x00;
inline constexpr std::uint8_t clock_manager_1 = 0x01;
inline constexpr std::uint8_t clock_manager_2 = 0x02;
inline constexpr std::uint8_t clock_manager_3 = 0x03;
inline constexpr std::uint8_t clock_manager_4 = 0x04;
inline constexpr std::uint8_t clock_manager_5 = 0x05;
inline constexpr std::uint8_t clock_manager_6 = 0x06;
inline constexpr std::uint8_t clock_manager_7 = 0x07;
inline constexpr std::uint8_t clock_manager_8 = 0x08;
inline constexpr std::uint8_t dac_serial = 0x09;
inline constexpr std::uint8_t adc_serial = 0x0A;
inline constexpr std::uint8_t system_0b = 0x0B;
inline constexpr std::uint8_t system_0c = 0x0C;
inline constexpr std::uint8_t system_0d = 0x0D;
inline constexpr std::uint8_t system_0e = 0x0E;
inline constexpr std::uint8_t system_0f = 0x0F;
inline constexpr std::uint8_t system_10 = 0x10;
inline constexpr std::uint8_t system_11 = 0x11;
inline constexpr std::uint8_t system_12 = 0x12;
inline constexpr std::uint8_t system_13 = 0x13;
inline constexpr std::uint8_t system_14 = 0x14;
inline constexpr std::uint8_t adc_15 = 0x15;
inline constexpr std::uint8_t adc_gain = 0x16;
inline constexpr std::uint8_t adc_17 = 0x17;
inline constexpr std::uint8_t adc_18 = 0x18;
inline constexpr std::uint8_t adc_19 = 0x19;
inline constexpr std::uint8_t adc_1a = 0x1A;
inline constexpr std::uint8_t adc_1b = 0x1B;
inline constexpr std::uint8_t adc_1c = 0x1C;
inline constexpr std::uint8_t dac_31 = 0x31;
inline constexpr std::uint8_t dac_volume = 0x32;
inline constexpr std::uint8_t dac_33 = 0x33;
inline constexpr std::uint8_t dac_34 = 0x34;
inline constexpr std::uint8_t dac_35 = 0x35;
inline constexpr std::uint8_t dac_37 = 0x37;
inline constexpr std::uint8_t gpio_44 = 0x44;
inline constexpr std::uint8_t gp_45 = 0x45;

inline constexpr std::uint8_t master_mode_mask = 0x40;
inline constexpr std::uint8_t clock_source_sclk_mask = 0x80;
inline constexpr std::uint8_t mclk_invert_mask = 0x40;
inline constexpr std::uint8_t sclk_invert_mask = 0x20;
inline constexpr std::uint8_t clock_pre_divider_mask = 0xE0;
inline constexpr std::uint8_t clock_pre_multiplier_mask = 0x18;
inline constexpr std::uint8_t adc_osr_mask = 0x3F;
inline constexpr std::uint8_t dac_osr_mask = 0x7F;
inline constexpr std::uint8_t adc_divider_mask = 0xF0;
inline constexpr std::uint8_t dac_divider_mask = 0x0F;
inline constexpr std::uint8_t lrck_high_mask = 0x3F;
inline constexpr std::uint8_t bclk_divider_mask = 0x1F;
inline constexpr std::uint8_t serial_format_mask = 0x03;
inline constexpr std::uint8_t word_length_mask = 0x1C;
inline constexpr std::uint8_t serial_power_down_mask = 0x40;
inline constexpr std::uint8_t dmic_enable_mask = 0x40;
inline constexpr std::uint8_t dac_mute_mask = 0x60;
inline constexpr std::uint8_t dac_volume_mask = 0xFF;
}
