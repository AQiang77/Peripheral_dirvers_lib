/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 *
 * Adapted from the supplied esp_eth_phy_ip101.c. Generic IEEE 802.3
 * operations remain delegated to ESP-IDF's PHY framework.
 */
#include <pdl/drivers/eth/ip101/ip101.hpp>

#include <cstdlib>
#include <cstdint>

#include <driver/gpio.h>
#include <esp_eth_phy_802_3.h>

#include <pdl/core/log.hpp>

#include "ip101_registers.hpp"

namespace
{
namespace reg = pdl::eth::ip101::registers;

esp_err_t selectStatusPage(phy_802_3_t &chip)
{
    auto *eth = chip.eth;
    std::uint32_t value{};
    esp_err_t error = eth->phy_reg_read(eth, chip.addr, reg::page_control, &value);
    if (error != ESP_OK)
        return error;
    // Preserve reserved bits; PCR has only the five-bit page selector.
    value = (value & ~reg::page_mask) | reg::status_page;
    return eth->phy_reg_write(eth, chip.addr, reg::page_control, value);
}

esp_err_t getLink(esp_eth_phy_t *phy)
{
    auto &chip = *esp_eth_phy_into_phy_802_3(phy);
    auto *eth = chip.eth;
    if (eth == nullptr)
        return ESP_ERR_INVALID_STATE;

    esp_err_t error = selectStatusPage(chip);
    std::uint32_t status{};
    if (error == ESP_OK)
        error = eth->phy_reg_read(eth, chip.addr, reg::specific_status, &status);
    if (error != ESP_OK)
    {
        PDL_LOGE("IP101 link status read failed: 0x%X", static_cast<unsigned int>(error));
        return error;
    }

    const eth_link_t link = (status & reg::link_up) ? ETH_LINK_UP : ETH_LINK_DOWN;
    if (chip.link_status == link)
        return ESP_OK;

    if (link == ETH_LINK_UP)
    {
        eth_speed_t speed{};
        eth_duplex_t duplex{};
        switch (status & reg::operation_mode_mask)
        {
        case 1: speed = ETH_SPEED_10M; duplex = ETH_DUPLEX_HALF; break;
        case 2: speed = ETH_SPEED_100M; duplex = ETH_DUPLEX_HALF; break;
        case 5: speed = ETH_SPEED_10M; duplex = ETH_DUPLEX_FULL; break;
        case 6: speed = ETH_SPEED_100M; duplex = ETH_DUPLEX_FULL; break;
        default:
            PDL_LOGE("IP101 invalid operation mode: %u",
                     static_cast<unsigned int>(status & reg::operation_mode_mask));
            return ESP_ERR_INVALID_RESPONSE;
        }

        std::uint32_t partner{};
        error = eth->phy_reg_read(eth, chip.addr, reg::partner_ability, &partner);
        if (error != ESP_OK)
            return error;
        const std::uintptr_t pause =
            duplex == ETH_DUPLEX_FULL && (partner & reg::symmetric_pause) ? 1U : 0U;
        // ESP-IDF mediator carries these enum/integer values in void* slots.
        error = eth->on_state_changed(eth, ETH_STATE_SPEED,
            reinterpret_cast<void *>(static_cast<std::uintptr_t>(speed)));
        if (error == ESP_OK)
            error = eth->on_state_changed(eth, ETH_STATE_DUPLEX,
                reinterpret_cast<void *>(static_cast<std::uintptr_t>(duplex)));
        if (error == ESP_OK)
            error = eth->on_state_changed(eth, ETH_STATE_PAUSE, reinterpret_cast<void *>(pause));
        if (error != ESP_OK)
            return error;
    }

    error = eth->on_state_changed(eth, ETH_STATE_LINK,
        reinterpret_cast<void *>(static_cast<std::uintptr_t>(link)));
    // Failed notifications must be retried by the next poll.
    if (error == ESP_OK)
    {
        chip.link_status = link;
        PDL_LOGD("IP101 link %s", link == ETH_LINK_UP ? "up" : "down");
    }
    return error;
}

esp_err_t initializePhy(esp_eth_phy_t *phy)
{
    auto &chip = *esp_eth_phy_into_phy_802_3(phy);
    if (chip.eth == nullptr)
        return ESP_ERR_INVALID_STATE;

    esp_err_t error = esp_eth_phy_802_3_basic_phy_init(&chip);
    std::uint32_t oui{};
    std::uint8_t model{};
    if (error == ESP_OK)
        error = esp_eth_phy_802_3_read_oui(&chip, &oui);
    if (error == ESP_OK)
        error = esp_eth_phy_802_3_read_manufac_info(&chip, &model, nullptr);
    if (error == ESP_OK && (oui != reg::oui || model != reg::model))
    {
        PDL_LOGE("IP101 identity mismatch: OUI 0x%X, model 0x%X",
                 static_cast<unsigned int>(oui), static_cast<unsigned int>(model));
        error = ESP_ERR_NOT_FOUND;
    }
    if (error != ESP_OK)
    {
        // Address detection can fail before a valid address is known.
        if (chip.addr >= 0 && chip.addr <= 31)
        {
            const esp_err_t cleanup = esp_eth_phy_802_3_basic_phy_deinit(&chip);
            if (cleanup != ESP_OK)
                PDL_LOGE("IP101 initialization cleanup failed: 0x%X",
                         static_cast<unsigned int>(cleanup));
        }
        PDL_LOGE("IP101 initialization failed: 0x%X", static_cast<unsigned int>(error));
        return error;
    }
    PDL_LOGI("IP101 initialized at PHY address %d", chip.addr);
    return ESP_OK;
}
}

namespace pdl::eth
{
esp_err_t newIp101Phy(const eth_phy_config_t &config, esp_eth_phy_t **out_phy)
{
    if (out_phy == nullptr || config.phy_addr < ESP_ETH_PHY_ADDR_AUTO ||
        config.phy_addr > 31 || config.reset_timeout_ms == 0 ||
        config.autonego_timeout_ms == 0 || config.hw_reset_assert_time_us < 0 ||
        config.post_hw_reset_delay_ms < ESP_ETH_NO_POST_HW_RESET_DELAY ||
        config.reset_gpio_num < -1 ||
        (config.reset_gpio_num != -1 && !GPIO_IS_VALID_OUTPUT_GPIO(config.reset_gpio_num)))
        return ESP_ERR_INVALID_ARG;

    auto adjusted = config;
    if (adjusted.hw_reset_assert_time_us == 0)
        adjusted.hw_reset_assert_time_us = reg::reset_assert_us;
    if (adjusted.post_hw_reset_delay_ms == 0)
        adjusted.post_hw_reset_delay_ms = reg::post_reset_ms;

    // The inherited SDK del callback uses free(), so allocate with calloc().
    auto *chip = static_cast<phy_802_3_t *>(std::calloc(1, sizeof(phy_802_3_t)));
    if (chip == nullptr)
        return ESP_ERR_NO_MEM;
    const esp_err_t error = esp_eth_phy_802_3_obj_config_init(chip, &adjusted);
    if (error != ESP_OK)
    {
        std::free(chip);
        return error;
    }
    chip->parent.init = initializePhy;
    chip->parent.get_link = getLink;
    *out_phy = &chip->parent;
    return ESP_OK;
}
}
