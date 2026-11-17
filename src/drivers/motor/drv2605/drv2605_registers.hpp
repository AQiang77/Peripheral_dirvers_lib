#pragma once

#include <cstdint>

namespace pdl::motor::drv2605_registers
{
constexpr std::uint8_t status = 0x00;
constexpr std::uint8_t mode = 0x01;
constexpr std::uint8_t realtime_input = 0x02;
constexpr std::uint8_t library = 0x03;
constexpr std::uint8_t waveform_sequence_1 = 0x04;
constexpr std::uint8_t go = 0x0C;
constexpr std::uint8_t overdrive_time = 0x0D;
constexpr std::uint8_t sustain_positive_time = 0x0E;
constexpr std::uint8_t sustain_negative_time = 0x0F;
constexpr std::uint8_t brake_time = 0x10;
constexpr std::uint8_t audio_maximum_input = 0x13;
constexpr std::uint8_t rated_voltage = 0x16;
constexpr std::uint8_t overdrive_clamp_voltage = 0x17;
constexpr std::uint8_t auto_calibration_compensation = 0x18;
constexpr std::uint8_t auto_calibration_back_emf = 0x19;
constexpr std::uint8_t feedback_control = 0x1A;
constexpr std::uint8_t control_3 = 0x1D;

constexpr std::uint8_t status_device_id_mask = 0xE0;
constexpr std::uint8_t status_device_id_shift = 5;
constexpr std::uint8_t status_diagnostic_result = 0x08;
constexpr std::uint8_t mode_selection_mask = 0x47;
constexpr std::uint8_t library_selection_mask = 0x07;
constexpr std::uint8_t go_bit = 0x01;
constexpr std::uint8_t feedback_lra_mode = 0x80;
constexpr std::uint8_t control_3_rtp_open_loop = 0x20;
constexpr std::uint8_t control_3_lra_open_loop = 0x01;
}
