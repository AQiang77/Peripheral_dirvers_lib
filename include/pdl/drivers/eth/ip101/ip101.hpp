#pragma once

#if defined(__has_include)
#  if __has_include(<esp_eth_phy_ip101.h>)
#    include <esp_eth_phy_ip101.h>
#  else
#    include <esp_eth_phy.h>
#  endif
#else
#  include <esp_eth_phy.h>
#endif

namespace pdl::eth
{
// ESP-IDF IEEE 802.3 framework extension (ESP-IDF 5.5 or newer).
// The caller owns the MAC, MDIO/MDC/RMII wiring, clock and reset GPIO choice.
// config.phy_addr: ESP_ETH_PHY_ADDR_AUTO or 0..31; timeouts must be nonzero.
// Zero reset timings select IP101 defaults: 10000 us asserted, 10 ms settle.
// ESP_ETH_NO_POST_HW_RESET_DELAY explicitly disables the post-reset delay.
// Creation only allocates/configures the object; esp_eth_driver_install()
// attaches the mediator, resets and initializes the PHY. Use the SDK's
// lifecycle and ioctl APIs, then uninstall the Ethernet driver before
// phy->del(phy). Do not access the PHY concurrently outside that framework.
// out_phy remains unchanged on failure. Does not override the SDK factory.
[[nodiscard]] esp_err_t newIp101Phy(
    const eth_phy_config_t &config, esp_eth_phy_t **out_phy);
}
