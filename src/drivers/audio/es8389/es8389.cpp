/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <pdl/drivers/audio/es8389/es8389.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include <pdl/core/log.hpp>

#include "es8389_registers.hpp"

namespace
{
namespace reg = pdl::audio::es8389_registers;

struct ClockCoefficient
{
    std::uint16_t ratio;
    std::uint32_t mclk_hz;
    std::uint32_t sample_rate_hz;
    std::array<std::uint8_t, 21> values;
};

constexpr std::array<std::uint8_t, 21> kClockRegisters{
    reg::clock_04,
    reg::clock_05,
    reg::clock_06,
    reg::clock_07,
    reg::clock_08,
    reg::clock_09,
    reg::clock_0a,
    reg::clock_0f,
    reg::clock_11,
    reg::adc_serial_21,
    reg::adc_serial_22,
    reg::adc_serial_26,
    reg::adc_serial_30,
    reg::dac_41,
    reg::dac_42,
    reg::dac_43,
    reg::chip_misc,
    reg::csm_state,
    0x16,
    0x18,
    0x19,
};

constexpr ClockCoefficient kClockCoefficients[]{
    {32, 256000, 8000, {0x00, 0x57, 0x84, 0xD0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {36, 288000, 8000, {0x00, 0x55, 0x84, 0xD0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x23, 0x8F, 0xB7, 0xC0, 0x1F, 0x8F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {48, 384000, 8000, {0x02, 0x5F, 0x04, 0xC0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {64, 512000, 8000, {0x00, 0x4D, 0x24, 0xC0, 0x03, 0xD1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {72, 576000, 8000, {0x00, 0x45, 0x24, 0xC0, 0x01, 0xD1, 0x90, 0x00, 0x00, 0x23, 0x8F, 0xB7, 0xC0, 0x1F, 0x8F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {96, 768000, 8000, {0x02, 0x57, 0x84, 0xD0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {128, 1024000, 8000, {0x00, 0x45, 0x04, 0xD0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {192, 1536000, 8000, {0x02, 0x4D, 0x24, 0xC0, 0x03, 0xD1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {256, 2048000, 8000, {0x01, 0x45, 0x04, 0xD0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {288, 2304000, 8000, {0x01, 0x51, 0x00, 0xC0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x23, 0x8F, 0xB7, 0xC0, 0x1F, 0x8F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {384, 3072000, 8000, {0x02, 0x45, 0x04, 0xD0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {512, 4096000, 8000, {0x00, 0x41, 0x04, 0xE0, 0x00, 0xD1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {768, 6144000, 8000, {0x05, 0x45, 0x04, 0xD0, 0x03, 0xC1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {1024, 8192000, 8000, {0x01, 0x41, 0x06, 0xE0, 0x00, 0xD1, 0xB0, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {1536, 12288000, 8000, {0x02, 0x41, 0x04, 0xE0, 0x00, 0xD1, 0xB0, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {1625, 13000000, 8000, {0x40, 0x6E, 0x05, 0xC8, 0x01, 0xC2, 0x90, 0x40, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {2048, 16384000, 8000, {0x03, 0x44, 0x01, 0xC0, 0x00, 0xD2, 0x80, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {2304, 18432000, 8000, {0x11, 0x45, 0x25, 0xF0, 0x00, 0xD1, 0xB0, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {3072, 24576000, 8000, {0x05, 0x44, 0x01, 0xC0, 0x00, 0xD2, 0x80, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {32, 512000, 16000, {0x00, 0x55, 0x84, 0xD0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {36, 576000, 16000, {0x00, 0x55, 0x84, 0xD0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x23, 0x8F, 0xB7, 0xC0, 0x1F, 0x8F, 0x01, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {48, 768000, 16000, {0x02, 0x57, 0x04, 0xC0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {50, 800000, 16000, {0x00, 0x7E, 0x01, 0xD9, 0x00, 0xC2, 0x80, 0x00, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0xC7, 0x95, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {64, 1024000, 16000, {0x00, 0x45, 0x24, 0xC0, 0x01, 0xD1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {72, 1152000, 16000, {0x00, 0x45, 0x24, 0xC0, 0x01, 0xD1, 0x90, 0x00, 0x00, 0x23, 0x8F, 0xB7, 0xC0, 0x1F, 0x8F, 0x01, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {96, 1536000, 16000, {0x02, 0x55, 0x84, 0xD0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {128, 2048000, 16000, {0x00, 0x51, 0x04, 0xD0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {144, 2304000, 16000, {0x00, 0x51, 0x00, 0xC0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x23, 0x8F, 0xB7, 0xC0, 0x1F, 0x8F, 0x01, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {192, 3072000, 16000, {0x02, 0x65, 0x25, 0xE0, 0x00, 0xE1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {256, 4096000, 16000, {0x00, 0x41, 0x04, 0xC0, 0x01, 0xD1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {300, 4800000, 16000, {0x02, 0x66, 0x01, 0xD9, 0x00, 0xC2, 0x80, 0x00, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0xC7, 0x95, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {384, 6144000, 16000, {0x02, 0x51, 0x04, 0xD0, 0x01, 0xC1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {512, 8192000, 16000, {0x01, 0x41, 0x04, 0xC0, 0x01, 0xD1, 0x90, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {750, 12000000, 16000, {0x0E, 0x7E, 0x01, 0xC9, 0x00, 0xC2, 0x80, 0x40, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0xC7, 0x95, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {768, 12288000, 16000, {0x02, 0x41, 0x04, 0xC0, 0x01, 0xD1, 0x90, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {1024, 16384000, 16000, {0x03, 0x41, 0x04, 0xC0, 0x01, 0xD1, 0x90, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {1152, 18432000, 16000, {0x08, 0x51, 0x04, 0xD0, 0x01, 0xC1, 0x90, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {1200, 19200000, 16000, {0x0B, 0x66, 0x01, 0xD9, 0x00, 0xC2, 0x80, 0x40, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0xC7, 0x95, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {1500, 24000000, 16000, {0x0E, 0x26, 0x01, 0xD9, 0x00, 0xC2, 0x80, 0xC0, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0xC7, 0x95, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {1536, 24576000, 16000, {0x05, 0x41, 0x04, 0xC0, 0x01, 0xD1, 0x90, 0xC0, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0xFF, 0x7F, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {1625, 26000000, 16000, {0x40, 0x6E, 0x05, 0xC8, 0x01, 0xC2, 0x90, 0xC0, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x12, 0x31, 0x0E}},
    {800, 19200000, 24000, {0x07, 0x66, 0x01, 0xD9, 0x00, 0xC2, 0x80, 0x40, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0xC7, 0x95, 0x00, 0x12, 0x00, 0x1A, 0x49, 0x14}},
    {600, 19200000, 32000, {0x05, 0x46, 0x01, 0xD8, 0x10, 0xD2, 0x80, 0x40, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x23, 0x61, 0x1B}},
    {32, 1411200, 44100, {0x00, 0x45, 0xA4, 0xD0, 0x10, 0xD1, 0x80, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {64, 2822400, 44100, {0x00, 0x51, 0x00, 0xC0, 0x10, 0xC1, 0x80, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {128, 5644800, 44100, {0x00, 0x41, 0x04, 0xD0, 0x10, 0xD1, 0x80, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {256, 11289600, 44100, {0x01, 0x41, 0x04, 0xD0, 0x10, 0xD1, 0x80, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {512, 22579200, 44100, {0x03, 0x41, 0x04, 0xD0, 0x10, 0xD1, 0x80, 0xC0, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {32, 1536000, 48000, {0x00, 0x45, 0xA4, 0xD0, 0x10, 0xD1, 0x80, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {48, 2304000, 48000, {0x02, 0x55, 0x04, 0xC0, 0x10, 0xC1, 0x80, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {50, 2400000, 48000, {0x00, 0x76, 0x01, 0xC8, 0x10, 0xC2, 0x80, 0x00, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {64, 3072000, 48000, {0x00, 0x51, 0x04, 0xC0, 0x10, 0xC1, 0x80, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {100, 4800000, 48000, {0x00, 0x46, 0x01, 0xD8, 0x10, 0xD2, 0x80, 0x00, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {125, 6000000, 48000, {0x04, 0x6E, 0x05, 0xC8, 0x10, 0xC2, 0x80, 0x00, 0x01, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {128, 6144000, 48000, {0x00, 0x41, 0x04, 0xD0, 0x10, 0xD1, 0x80, 0x00, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {200, 9600000, 48000, {0x01, 0x46, 0x01, 0xD8, 0x10, 0xD2, 0x80, 0x00, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {250, 12000000, 48000, {0x04, 0x76, 0x01, 0xC8, 0x10, 0xC2, 0x80, 0x40, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {256, 12288000, 48000, {0x01, 0x41, 0x04, 0xD0, 0x10, 0xD1, 0x80, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {384, 18432000, 48000, {0x02, 0x41, 0x04, 0xD0, 0x10, 0xD1, 0x80, 0x40, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {400, 19200000, 48000, {0x03, 0x46, 0x01, 0xD8, 0x10, 0xD2, 0x80, 0x40, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {500, 24000000, 48000, {0x04, 0x46, 0x01, 0xD8, 0x10, 0xD2, 0x80, 0xC0, 0x00, 0x18, 0x95, 0xD0, 0xC0, 0x63, 0x95, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {512, 24576000, 48000, {0x03, 0x41, 0x04, 0xD0, 0x10, 0xD1, 0x80, 0xC0, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {800, 38400000, 48000, {0x18, 0x45, 0x04, 0xC0, 0x10, 0xC1, 0x80, 0xC0, 0x00, 0x1F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x00, 0x12, 0x00, 0x35, 0x91, 0x28}},
    {128, 11289600, 88200, {0x00, 0x50, 0x00, 0xC0, 0x10, 0xC1, 0x80, 0x40, 0x00, 0x9F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x80, 0x12, 0xC0, 0x32, 0x89, 0x25}},
    {64, 6144000, 96000, {0x00, 0x41, 0x00, 0xD0, 0x10, 0xD1, 0x80, 0x00, 0x00, 0x9F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x80, 0x12, 0xC0, 0x35, 0x91, 0x28}},
    {256, 24576000, 96000, {0x00, 0x40, 0x00, 0xC0, 0x10, 0xC1, 0x80, 0xC0, 0x00, 0x9F, 0x7F, 0xBF, 0xC0, 0x7F, 0x7F, 0x80, 0x12, 0xC0, 0x35, 0x91, 0x28}},
    {128, 24576000, 192000, {0x00, 0x50, 0x00, 0xC0, 0x18, 0xC1, 0x81, 0xC0, 0x00, 0x8F, 0x7F, 0xEF, 0xC0, 0x3F, 0x7F, 0x80, 0x12, 0xC0, 0x3F, 0xF9, 0x3F}},
    {50, 400000, 8000, {0x00, 0x75, 0x05, 0xC8, 0x01, 0xC1, 0x90, 0x10, 0x00, 0x18, 0xC7, 0xD0, 0xC0, 0x8F, 0xC7, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {600, 4800000, 8000, {0x05, 0x65, 0x25, 0xF9, 0x00, 0xD1, 0x90, 0x10, 0x00, 0x18, 0xC7, 0xD0, 0xC0, 0x8F, 0xC7, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {1500, 12000000, 8000, {0x0E, 0x25, 0x25, 0xE8, 0x00, 0xD1, 0x90, 0x40, 0x00, 0x31, 0xC7, 0xC5, 0x00, 0x8F, 0xC7, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {2400, 19200000, 8000, {0x0B, 0x01, 0x00, 0xD0, 0x00, 0xD1, 0x80, 0x90, 0x00, 0x31, 0xC7, 0xC5, 0x00, 0xC7, 0xC7, 0x00, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {3000, 24000000, 8000, {0x0E, 0x24, 0x05, 0xD0, 0x00, 0xC2, 0x80, 0xC0, 0x00, 0x31, 0xC7, 0xC5, 0x00, 0x8F, 0xC7, 0x01, 0x12, 0x00, 0x09, 0x19, 0x07}},
    {3250, 26000000, 8000, {0x40, 0x05, 0xA4, 0xC0, 0x00, 0xD1, 0x80, 0xD0, 0x00, 0x31, 0xC7, 0xC5, 0x00, 0xC7, 0xC7, 0x00, 0x12, 0x00, 0x09, 0x19, 0x07}},
};

constexpr std::uint8_t kLeftChannel =
    static_cast<std::uint8_t>(pdl::audio::Es8389MicrophoneChannel::left);
constexpr std::uint8_t kRightChannel =
    static_cast<std::uint8_t>(pdl::audio::Es8389MicrophoneChannel::right);

bool isValidInput(pdl::audio::Es8389MicrophoneInput input) noexcept
{
    using pdl::audio::Es8389MicrophoneInput;
    return input == Es8389MicrophoneInput::differential ||
           input == Es8389MicrophoneInput::primary_single_ended ||
           input == Es8389MicrophoneInput::secondary_single_ended;
}

bool isValidGain(pdl::audio::Es8389MicrophoneGain gain) noexcept
{
    using pdl::audio::Es8389MicrophoneGain;
    switch (gain)
    {
    case Es8389MicrophoneGain::db0:
    case Es8389MicrophoneGain::db3_5:
    case Es8389MicrophoneGain::db6_5:
    case Es8389MicrophoneGain::db9_5:
    case Es8389MicrophoneGain::db12_5:
    case Es8389MicrophoneGain::db15_5:
    case Es8389MicrophoneGain::db18_5:
    case Es8389MicrophoneGain::db21_5:
    case Es8389MicrophoneGain::db24_5:
    case Es8389MicrophoneGain::db27_5:
    case Es8389MicrophoneGain::db30_5:
    case Es8389MicrophoneGain::db33_5:
    case Es8389MicrophoneGain::db36_5:
        return true;
    default:
        return false;
    }
}

bool wordLengthBits(
    pdl::audio::Es8389WordLength word_length,
    std::uint8_t &bits,
    std::uint8_t &register_value) noexcept
{
    using pdl::audio::Es8389WordLength;
    switch (word_length)
    {
    case Es8389WordLength::bits16:
        bits = 16;
        register_value = 3U << 5U;
        return true;
    case Es8389WordLength::bits18:
        bits = 18;
        register_value = 2U << 5U;
        return true;
    case Es8389WordLength::bits20:
        bits = 20;
        register_value = 1U << 5U;
        return true;
    case Es8389WordLength::bits24:
        bits = 24;
        register_value = 0;
        return true;
    case Es8389WordLength::bits32:
        bits = 32;
        register_value = 4U << 5U;
        return true;
    default:
        return false;
    }
}

}

namespace pdl::audio
{
Es8389::Es8389(I2cDevice &device, Delay &delay) noexcept
    : device_(device), delay_(delay)
{
}

Status Es8389::initialize(const Es8389Config &config)
{
    if (initialized_)
        return Status::already_initialized;
    if (config.mclk_divider == 0U || !isValidInput(config.left_input) ||
        !isValidInput(config.right_input))
    {
        return Status::invalid_argument;
    }

    Status status = device_.initialize();
    if (isError(status))
    {
        PDL_LOGE("Failed to initialize ES8389 transport: %s", statusName(status));
        return status;
    }

    config_ = config;
    initialized_ = true;
    enabled_ = false;

    const auto fail = [this](Status failure) {
        const Status cleanup = device_.deinitialize();
        if (isError(cleanup))
        {
            PDL_LOGE("Failed to clean up ES8389 transport: %s", statusName(cleanup));
        }
        initialized_ = false;
        enabled_ = false;
        return failure;
    };

    constexpr RegisterValue initialization_sequence[]{
        {reg::isolation, 0x00}, {reg::reset, 0x7E},
        {reg::isolation, 0x38}, {reg::adc_serial_24, 0x64},
        {reg::adc_serial_25, 0x04}, {reg::dac_45, 0x03},
        {reg::vmid_control, 0x2A}, {reg::analog_61, 0xC9},
        {reg::analog_62, 0x4F}, {reg::analog_63, 0x06},
        {reg::analog_6b, 0x00}, {reg::analog_6d, 0x16},
        {reg::analog_6e, 0xAA}, {reg::analog_6f, 0x66},
        {reg::analog_70, 0x99}, {reg::adc_serial_23, 0x00},
        {reg::clock_10, 0xC4}, {reg::misc_control, 0x08},
        {reg::csm_state, 0x00}, {0x12, 0x01}, {0x13, 0x01},
        {0x14, 0x01}, {0x15, 0x01}, {0x16, 0x35}, {0x17, 0x09},
        {0x18, 0x91}, {0x19, 0x28}, {0x1A, 0x01}, {0x1B, 0x01},
        {0x1C, 0x11}, {reg::adc_serial_2a, 0x00},
        {reg::adc_serial_20, 0x60}, {reg::dac_40, 0x60},
        {reg::chip_misc, 0x01}, {reg::clock_02, 0x00},
        {reg::clock_04, 0x00}, {reg::clock_05, 0x10},
        {reg::clock_06, 0x00}, {reg::clock_07, 0xC0},
        {reg::clock_08, 0x00}, {reg::clock_09, 0xC0},
        {reg::clock_0a, 0x80}, {reg::clock_0b, 0x04},
        {reg::clock_0f, 0x10}, {reg::adc_serial_21, 0x1F},
        {reg::adc_serial_22, 0x7F}, {reg::adc_serial_2f, 0xC0},
        {reg::adc_serial_30, 0xF4}, {reg::adc_serial_31, 0x00},
        {reg::dac_44, 0x00}, {reg::dac_41, 0x7F},
        {reg::dac_42, 0x7F}, {reg::dac_43, 0x10},
        {reg::dac_49, 0x0F}, {0x4C, 0xC0},
        {reg::reset, 0x00}, {reg::clock_03, 0xC1},
        {reg::reset, 0x01}, {reg::dac_4d, 0x00},
        {reg::adc_serial_26, 0xBF}, {reg::adc_serial_27, 0xBF},
        {reg::adc_serial_28, 0xBF}, {reg::dac_volume_left, 0xBF},
        {reg::dac_volume_right, 0xBF}, {reg::dac_48, 0xBE},
    };

    status = writeSequence(
        initialization_sequence,
        static_cast<std::uint32_t>(
            sizeof(initialization_sequence) / sizeof(initialization_sequence[0])),
        100);
    if (isOk(status) && config.low_power_analog_drive)
    {
        constexpr RegisterValue low_power_sequence[]{
            {reg::analog_6b, 0x80},
            {reg::analog_6c, 0x0F},
            {reg::analog_70, 0x66},
        };
        status = writeSequence(
            low_power_sequence,
            static_cast<std::uint32_t>(
                sizeof(low_power_sequence) / sizeof(low_power_sequence[0])),
            100);
    }

    const std::uint8_t left_input = static_cast<std::uint8_t>(
        static_cast<std::uint8_t>(config.left_input) << 4U);
    const std::uint8_t right_input = static_cast<std::uint8_t>(
        static_cast<std::uint8_t>(config.right_input) << 4U);
    if (isOk(status))
        status = writeRegisterRaw(reg::microphone_gain_left, left_input, 100);
    if (isOk(status))
        status = writeRegisterRaw(reg::microphone_gain_right, right_input, 100);
    if (isOk(status))
    {
        status = writeRegisterRaw(
            reg::clock_0c,
            static_cast<std::uint8_t>(config.mclk_divider >> 8U),
            100);
    }
    if (isOk(status))
    {
        status = writeRegisterRaw(
            reg::clock_0d,
            static_cast<std::uint8_t>(config.mclk_divider & 0xFFU),
            100);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::misc_control,
            reg::master_mode,
            config.master_mode ? reg::master_mode : 0U,
            100);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::clock_02,
            reg::clock_source_mask,
            config.use_mclk ? 0U : reg::clock_source_sclk,
            100);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::clock_02,
            reg::mclk_inverted,
            config.invert_mclk ? reg::mclk_inverted : 0U,
            100);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::clock_02,
            reg::sclk_inverted,
            config.invert_sclk ? reg::sclk_inverted : 0U,
            100);
    }
    if (isOk(status) && !config.no_dac_reference)
    {
        status = updateRegisterBits(reg::adc_serial_23, 0x80, 0x80, 100);
    }
    if (isOk(status))
    {
        status = writeRegisterRaw(
            reg::chip_misc,
            config.no_dac_reference ? 0x12 : 0x1A,
            100);
    }
    if (isError(status))
    {
        PDL_LOGE("ES8389 initialization failed: %s", statusName(status));
        return fail(status);
    }

    if (config.enable_after_initialization)
    {
        status = setEnabled(true);
        if (isError(status))
            return fail(status);
    }

    PDL_LOGI(
        "ES8389 initialized in %s mode using %s",
        config.master_mode ? "master" : "slave",
        config.use_mclk ? "MCLK" : "SCLK-derived clock");
    return Status::ok;
}

Status Es8389::deinitialize()
{
    if (!initialized_)
        return Status::not_initialized;

    Status first_error = setMuted(true);
    const Status suspend_status = suspend(100);
    if (isOk(first_error) && isError(suspend_status))
        first_error = suspend_status;

    const Status transport_status = device_.deinitialize();
    if (isError(transport_status))
        return transport_status;

    initialized_ = false;
    enabled_ = false;
    PDL_LOGI("ES8389 deinitialized");
    return first_error;
}

bool Es8389::isInitialized() const noexcept
{
    return initialized_;
}

Status Es8389::configureSample(
    const Es8389SampleConfig &config,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (config.sample_rate_hz == 0U)
        return Status::invalid_argument;

    std::uint8_t bits{};
    std::uint8_t unused_register_value{};
    if (!wordLengthBits(config.word_length, bits, unused_register_value))
        return Status::invalid_argument;

    std::uint32_t mclk_frequency_hz = config.mclk_frequency_hz;
    if (!config_.use_mclk)
    {
        const std::uint64_t multiplier =
            static_cast<std::uint64_t>(bits) *
            (config_.no_dac_reference ? 2U : 4U);
        const std::uint64_t generated_frequency =
            static_cast<std::uint64_t>(config.sample_rate_hz) * multiplier;
        if (generated_frequency > std::numeric_limits<std::uint32_t>::max())
            return Status::invalid_argument;
        mclk_frequency_hz = static_cast<std::uint32_t>(generated_frequency);
    }

    Status status = Status::ok;
    if (mclk_frequency_hz != 0U)
    {
        status = configureClock(
            config.sample_rate_hz,
            mclk_frequency_hz,
            timeout_ms);
    }
    if (isOk(status))
        status = configureWordLength(config.word_length, timeout_ms);
    if (isOk(status))
        status = configureSerialFormat(config.format, timeout_ms);
    return status;
}

Status Es8389::setEnabled(bool enabled, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (enabled == enabled_)
        return Status::ok;

    Status status = Status::ok;
    if (enabled)
    {
        status = setBiasOn(timeout_ms);
        if (isOk(status))
            status = setMuted(false, timeout_ms);
    }
    else
    {
        status = setMuted(true, timeout_ms);
        if (isOk(status))
            status = setBiasStandby(timeout_ms);
    }
    if (isOk(status))
        enabled_ = enabled;
    return status;
}

bool Es8389::isEnabled() const noexcept
{
    return initialized_ && enabled_;
}

Status Es8389::setMuted(bool muted, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    return updateRegisterBits(
        reg::dac_40,
        reg::mute_mask,
        muted ? reg::mute_mask : 0U,
        timeout_ms);
}

Status Es8389::readMuted(bool &muted, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t value{};
    const Status status = readRegisterRaw(reg::dac_40, value, timeout_ms);
    if (isOk(status))
        muted = (value & reg::mute_mask) == reg::mute_mask;
    return status;
}

Status Es8389::setVolumeDb(float decibels, std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;
    if (decibels < minimumVolumeDb || decibels > maximumVolumeDb)
        return Status::invalid_argument;

    const auto value = static_cast<std::uint8_t>(
        (decibels - minimumVolumeDb) * 2.0F + 0.5F);
    Status status = writeRegisterRaw(reg::dac_volume_left, value, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::dac_volume_right, value, timeout_ms);
    return status;
}

Status Es8389::readVolumeDb(float &decibels, std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t left{};
    Status status = readRegisterRaw(reg::dac_volume_left, left, timeout_ms);
    if (isError(status))
        return status;
    std::uint8_t right{};
    status = readRegisterRaw(reg::dac_volume_right, right, timeout_ms);
    if (isError(status))
        return status;
    if (left != right)
        return Status::invalid_data;

    decibels = minimumVolumeDb + static_cast<float>(left) * 0.5F;
    return Status::ok;
}

Status Es8389::setMicrophoneGain(
    Es8389MicrophoneGain gain,
    Es8389MicrophoneChannel channels,
    std::uint32_t timeout_ms)
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    const std::uint8_t channel_mask = static_cast<std::uint8_t>(channels);
    if (!isValidGain(gain) || channel_mask == 0U ||
        (channel_mask & static_cast<std::uint8_t>(~(kLeftChannel | kRightChannel))) != 0U)
    {
        return Status::invalid_argument;
    }

    const std::uint8_t value = static_cast<std::uint8_t>(gain);
    Status status = Status::ok;
    if ((channel_mask & kLeftChannel) != 0U)
    {
        status = updateRegisterBits(
            reg::microphone_gain_left,
            0x0F,
            value,
            timeout_ms);
    }
    if (isOk(status) && (channel_mask & kRightChannel) != 0U)
    {
        status = updateRegisterBits(
            reg::microphone_gain_right,
            0x0F,
            value,
            timeout_ms);
    }
    return status;
}

Status Es8389::readChipId(
    std::uint16_t &chip_id,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    if (isError(ready))
        return ready;

    std::uint8_t high{};
    Status status = readRegisterRaw(reg::chip_id_1, high, timeout_ms);
    if (isError(status))
        return status;
    std::uint8_t low{};
    status = readRegisterRaw(reg::chip_id_2, low, timeout_ms);
    if (isOk(status))
    {
        chip_id = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(high) << 8U) | low);
    }
    return status;
}

Status Es8389::readRegister(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : readRegisterRaw(address, value, timeout_ms);
}

Status Es8389::writeRegister(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const Status ready = checkReady(timeout_ms);
    return isError(ready)
               ? ready
               : writeRegisterRaw(address, value, timeout_ms);
}

Status Es8389::checkReady(std::uint32_t timeout_ms) const noexcept
{
    if (!initialized_)
        return Status::not_initialized;
    if (timeout_ms == 0U)
        return Status::invalid_argument;
    return Status::ok;
}

Status Es8389::readRegisterRaw(
    std::uint8_t address,
    std::uint8_t &value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t result{};
    const Status status = device_.writeRead(
        &address,
        sizeof(address),
        &result,
        sizeof(result),
        timeout_ms);
    if (isOk(status))
        value = result;
    return status;
}

Status Es8389::writeRegisterRaw(
    std::uint8_t address,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    const std::uint8_t data[]{address, value};
    return device_.write(data, sizeof(data), timeout_ms);
}

Status Es8389::updateRegisterBits(
    std::uint8_t address,
    std::uint8_t mask,
    std::uint8_t value,
    std::uint32_t timeout_ms) const
{
    std::uint8_t previous{};
    Status status = readRegisterRaw(address, previous, timeout_ms);
    if (isError(status))
        return status;

    const std::uint8_t updated = static_cast<std::uint8_t>(
        (previous & static_cast<std::uint8_t>(~mask)) | (value & mask));
    return updated == previous
               ? Status::ok
               : writeRegisterRaw(address, updated, timeout_ms);
}

Status Es8389::writeSequence(
    const RegisterValue *sequence,
    std::uint32_t count,
    std::uint32_t timeout_ms) const
{
    if (sequence == nullptr || count == 0U || timeout_ms == 0U)
        return Status::invalid_argument;

    for (std::uint32_t index = 0; index < count; ++index)
    {
        const Status status = writeRegisterRaw(
            sequence[index].address,
            sequence[index].value,
            timeout_ms);
        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Es8389::setBiasOn(std::uint32_t timeout_ms) const
{
    constexpr RegisterValue sequence[]{
        {reg::analog_61, 0xD9},
        {reg::analog_64, 0x8F},
        {reg::clock_10, 0xE4},
        {reg::reset, 0x01},
        {reg::clock_03, 0xC3},
        {reg::adc_serial_24, 0x6A},
        {reg::adc_serial_25, 0x0A},
    };

    Status status = writeRegisterRaw(reg::dac_4d, 0x00, timeout_ms);
    if (isOk(status))
        status = updateRegisterBits(reg::analog_69, 0x20, 0x20, timeout_ms);
    if (isOk(status))
    {
        status = writeSequence(
            sequence,
            static_cast<std::uint32_t>(sizeof(sequence) / sizeof(sequence[0])),
            timeout_ms);
    }
    return status;
}

Status Es8389::setBiasStandby(std::uint32_t timeout_ms) const
{
    Status status = updateRegisterBits(reg::dac_40, 0x03, 0x03, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::clock_10, 0xD4, timeout_ms);
    if (isError(status))
        return status;

    delay_.delayMilliseconds(70);
    constexpr RegisterValue sequence[]{
        {reg::analog_61, 0x59},
        {reg::analog_64, 0x00},
        {reg::clock_03, 0x00},
        {reg::reset, 0x7E},
    };
    status = writeSequence(
        sequence,
        static_cast<std::uint32_t>(sizeof(sequence) / sizeof(sequence[0])),
        timeout_ms);
    if (isOk(status))
        status = updateRegisterBits(reg::dac_40, 0x03, 0x00, timeout_ms);
    return status;
}

Status Es8389::suspend(std::uint32_t timeout_ms) const
{
    Status status = updateRegisterBits(reg::dac_40, 0x03, 0x03, timeout_ms);
    if (isOk(status))
        status = writeRegisterRaw(reg::clock_10, 0xD4, timeout_ms);
    if (isError(status))
        return status;

    delay_.delayMilliseconds(70);
    constexpr RegisterValue first_sequence[]{
        {reg::analog_61, 0x59},
        {reg::analog_64, 0x00},
        {reg::analog_63, 0x00},
        {reg::reset, 0x7E},
    };
    status = writeSequence(
        first_sequence,
        static_cast<std::uint32_t>(
            sizeof(first_sequence) / sizeof(first_sequence[0])),
        timeout_ms);
    if (isOk(status))
        status = updateRegisterBits(reg::dac_40, 0x03, 0x00, timeout_ms);

    constexpr RegisterValue second_sequence[]{
        {reg::misc_control, 0x28},
        {reg::vmid_control, 0x00},
        {reg::reset, 0x00},
        {reg::clock_10, 0xCC},
    };
    if (isOk(status))
    {
        status = updateRegisterBits(reg::analog_69, 0x20, 0x00, timeout_ms);
    }
    if (isOk(status))
    {
        status = writeSequence(
            second_sequence,
            static_cast<std::uint32_t>(
                sizeof(second_sequence) / sizeof(second_sequence[0])),
            timeout_ms);
    }
    if (isError(status))
        return status;

    delay_.delayMilliseconds(500);
    constexpr RegisterValue final_sequence[]{
        {reg::clock_10, 0x00},
        {reg::analog_61, 0x08},
        {reg::isolation, 0xC1},
        {reg::pull_down, 0x00},
    };
    return writeSequence(
        final_sequence,
        static_cast<std::uint32_t>(
            sizeof(final_sequence) / sizeof(final_sequence[0])),
        timeout_ms);
}

Status Es8389::configureClock(
    std::uint32_t sample_rate_hz,
    std::uint32_t mclk_frequency_hz,
    std::uint32_t timeout_ms) const
{
    const ClockCoefficient *coefficient = nullptr;
    for (const auto &candidate : kClockCoefficients)
    {
        if (candidate.sample_rate_hz == sample_rate_hz &&
            candidate.mclk_hz == mclk_frequency_hz)
        {
            coefficient = &candidate;
            break;
        }
    }
    if (coefficient == nullptr)
    {
        PDL_LOGE(
            "Unsupported ES8389 clock: sample=%u Hz, MCLK=%u Hz",
            static_cast<unsigned int>(sample_rate_hz),
            static_cast<unsigned int>(mclk_frequency_hz));
        return Status::unsupported;
    }

    for (std::size_t index = 0; index < kClockRegisters.size(); ++index)
    {
        const std::uint8_t address = kClockRegisters[index];
        const std::uint8_t value = coefficient->values[index];
        Status status = Status::ok;
        if (address == reg::clock_0f)
            status = updateRegisterBits(address, 0xC0, value, timeout_ms);
        else if (address == reg::adc_serial_30)
            status = updateRegisterBits(address, 0xC0, value, timeout_ms);
        else if (address == reg::dac_43)
            status = updateRegisterBits(address, 0x81, value, timeout_ms);
        else if (address == reg::chip_misc)
            status = updateRegisterBits(address, 0x73, value, timeout_ms);
        else
            status = writeRegisterRaw(address, value, timeout_ms);

        if (isError(status))
            return status;
    }
    return Status::ok;
}

Status Es8389::configureWordLength(
    Es8389WordLength word_length,
    std::uint32_t timeout_ms) const
{
    std::uint8_t bits{};
    std::uint8_t value{};
    if (!wordLengthBits(word_length, bits, value))
        return Status::invalid_argument;

    Status status = updateRegisterBits(
        reg::adc_serial_20,
        reg::data_length_mask,
        value,
        timeout_ms);
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::dac_40,
            reg::data_length_mask,
            value,
            timeout_ms);
    }
    return status;
}

Status Es8389::configureSerialFormat(
    Es8389SerialFormat format,
    std::uint32_t timeout_ms) const
{
    std::uint8_t format_value{};
    std::uint8_t clock_value{};
    switch (format)
    {
    case Es8389SerialFormat::i2s:
        break;
    case Es8389SerialFormat::left_justified:
        format_value = 1U << 2U;
        clock_value = 0x40;
        break;
    case Es8389SerialFormat::dsp_a:
        format_value = 1U << 3U;
        clock_value = 0x80;
        break;
    case Es8389SerialFormat::dsp_b:
        format_value = 3U << 3U;
        clock_value = 0xA0;
        break;
    default:
        return Status::invalid_argument;
    }

    Status status = updateRegisterBits(
        reg::clock_0c,
        0xE0,
        clock_value,
        timeout_ms);
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::adc_serial_20,
            reg::format_mask,
            format_value,
            timeout_ms);
    }
    if (isOk(status))
    {
        status = updateRegisterBits(
            reg::dac_40,
            reg::format_mask,
            format_value,
            timeout_ms);
    }
    return status;
}
}
