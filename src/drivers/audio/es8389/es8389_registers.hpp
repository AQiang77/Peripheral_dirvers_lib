/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

namespace pdl::audio::es8389_registers
{
constexpr std::uint8_t reset = 0x00;
constexpr std::uint8_t misc_control = 0x01;
constexpr std::uint8_t clock_02 = 0x02;
constexpr std::uint8_t clock_03 = 0x03;
constexpr std::uint8_t clock_04 = 0x04;
constexpr std::uint8_t clock_05 = 0x05;
constexpr std::uint8_t clock_06 = 0x06;
constexpr std::uint8_t clock_07 = 0x07;
constexpr std::uint8_t clock_08 = 0x08;
constexpr std::uint8_t clock_09 = 0x09;
constexpr std::uint8_t clock_0a = 0x0A;
constexpr std::uint8_t clock_0b = 0x0B;
constexpr std::uint8_t clock_0c = 0x0C;
constexpr std::uint8_t clock_0d = 0x0D;
constexpr std::uint8_t clock_0f = 0x0F;
constexpr std::uint8_t clock_10 = 0x10;
constexpr std::uint8_t clock_11 = 0x11;
constexpr std::uint8_t adc_serial_20 = 0x20;
constexpr std::uint8_t adc_serial_21 = 0x21;
constexpr std::uint8_t adc_serial_22 = 0x22;
constexpr std::uint8_t adc_serial_23 = 0x23;
constexpr std::uint8_t adc_serial_24 = 0x24;
constexpr std::uint8_t adc_serial_25 = 0x25;
constexpr std::uint8_t adc_serial_26 = 0x26;
constexpr std::uint8_t adc_serial_27 = 0x27;
constexpr std::uint8_t adc_serial_28 = 0x28;
constexpr std::uint8_t adc_serial_2a = 0x2A;
constexpr std::uint8_t adc_serial_2f = 0x2F;
constexpr std::uint8_t adc_serial_30 = 0x30;
constexpr std::uint8_t adc_serial_31 = 0x31;
constexpr std::uint8_t dac_40 = 0x40;
constexpr std::uint8_t dac_41 = 0x41;
constexpr std::uint8_t dac_42 = 0x42;
constexpr std::uint8_t dac_43 = 0x43;
constexpr std::uint8_t dac_44 = 0x44;
constexpr std::uint8_t dac_45 = 0x45;
constexpr std::uint8_t dac_volume_left = 0x46;
constexpr std::uint8_t dac_volume_right = 0x47;
constexpr std::uint8_t dac_48 = 0x48;
constexpr std::uint8_t dac_49 = 0x49;
constexpr std::uint8_t dac_4d = 0x4D;
constexpr std::uint8_t vmid_control = 0x60;
constexpr std::uint8_t analog_61 = 0x61;
constexpr std::uint8_t analog_62 = 0x62;
constexpr std::uint8_t analog_63 = 0x63;
constexpr std::uint8_t analog_64 = 0x64;
constexpr std::uint8_t analog_69 = 0x69;
constexpr std::uint8_t analog_6b = 0x6B;
constexpr std::uint8_t analog_6c = 0x6C;
constexpr std::uint8_t analog_6d = 0x6D;
constexpr std::uint8_t analog_6e = 0x6E;
constexpr std::uint8_t analog_6f = 0x6F;
constexpr std::uint8_t analog_70 = 0x70;
constexpr std::uint8_t microphone_gain_left = 0x72;
constexpr std::uint8_t microphone_gain_right = 0x73;
constexpr std::uint8_t chip_misc = 0xF0;
constexpr std::uint8_t csm_state = 0xF1;
constexpr std::uint8_t pull_down = 0xF2;
constexpr std::uint8_t isolation = 0xF3;
constexpr std::uint8_t chip_id_1 = 0xFD;
constexpr std::uint8_t chip_id_2 = 0xFE;

constexpr std::uint8_t master_mode = 1U << 0U;
constexpr std::uint8_t mclk_inverted = 1U << 1U;
constexpr std::uint8_t sclk_inverted = 1U << 0U;
constexpr std::uint8_t clock_source_mask = 0xC0;
constexpr std::uint8_t clock_source_sclk = 1U << 6U;
constexpr std::uint8_t data_length_mask = 7U << 5U;
constexpr std::uint8_t format_mask = 7U << 2U;
constexpr std::uint8_t mute_mask = 0x03;
}
