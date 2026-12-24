#pragma once

#include <cstdint>

namespace pdl::motor::aw86224_registers
{
    constexpr std::uint8_t srst = 0x00;
    constexpr std::uint8_t playcfg2 = 0x07;
    constexpr std::uint8_t playcfg3 = 0x08;
    constexpr std::uint8_t playcfg4 = 0x09;
    constexpr std::uint8_t wavcfg1 = 0x0A;
    constexpr std::uint8_t wavcfg2 = 0x0B;
    constexpr std::uint8_t wavcfg9 = 0x12;
    constexpr std::uint8_t contcfg1 = 0x18;
    constexpr std::uint8_t contcfg3 = 0x1A;
    constexpr std::uint8_t contcfg6 = 0x1D;
    constexpr std::uint8_t contcfg7 = 0x1E;
    constexpr std::uint8_t contcfg8 = 0x1F;
    constexpr std::uint8_t contcfg9 = 0x20;
    constexpr std::uint8_t contcfg11 = 0x22;
    constexpr std::uint8_t contrd14 = 0x25;
    constexpr std::uint8_t contrd15 = 0x26;
    constexpr std::uint8_t rtpcfg1 = 0x2D;
    constexpr std::uint8_t rtpcfg2 = 0x2E;
    constexpr std::uint8_t rtpdata = 0x32;
    constexpr std::uint8_t glbrd5 = 0x3F;
    constexpr std::uint8_t ramaddrh = 0x40;
    constexpr std::uint8_t ramaddrl = 0x41;
    constexpr std::uint8_t ramdata = 0x42;
    constexpr std::uint8_t syscrtl1 = 0x43;
    constexpr std::uint8_t syscrtl2 = 0x44;
    constexpr std::uint8_t syscrtl7 = 0x49;
    constexpr std::uint8_t pwmcfg3 = 0x4E;
    constexpr std::uint8_t detcfg1 = 0x51;
    constexpr std::uint8_t detcfg2 = 0x52;
    constexpr std::uint8_t det_rl = 0x53;
    constexpr std::uint8_t det_vbat = 0x55;
    constexpr std::uint8_t det_lo = 0x57;
    constexpr std::uint8_t trimcfg3 = 0x5A;
    constexpr std::uint8_t chipid = 0x64;

    constexpr std::uint8_t chipid_reserved_mask = 0x41;
    constexpr std::uint8_t play_mode_mask = 0x03;
    constexpr std::uint8_t auto_brake_bit = 0x04;
    constexpr std::uint8_t stop_bit = 0x02;
    constexpr std::uint8_t go_bit = 0x01;
    constexpr std::uint8_t gain_bypass_bit = 0x40;
    constexpr std::uint8_t force_standby_bit = 0x40;
    constexpr std::uint8_t clock_bit = 0x08;
    constexpr std::uint8_t f0_detect_bit = 0x08;
    constexpr std::uint8_t f0_tracking_bit = 0x80;
    constexpr std::uint8_t dc_protection_bit = 0x80;
    constexpr std::uint8_t detection_rl_bit = 0x10;
    constexpr std::uint8_t detection_vbat_bit = 0x02;
    constexpr std::uint8_t detection_start_rl_bit = 0x01;
    constexpr std::uint8_t gain_field_mask = 0x07;
    constexpr std::uint8_t continuous_strength_mask = 0x7F;
    constexpr std::uint8_t loop_field_mask = 0xF0;
    constexpr std::uint8_t state_mask = 0x0F;

    constexpr std::uint8_t state_standby = 0x00;
    constexpr std::uint8_t state_continuous = 0x06;
    constexpr std::uint8_t state_ram = 0x07;
    constexpr std::uint8_t state_rtp = 0x08;
    constexpr std::uint8_t state_trigger = 0x09;
    constexpr std::uint8_t state_brake = 0x0B;
}
