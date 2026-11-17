# IP101 Ethernet PHY

`pdl::eth::newIp101Phy()` is an **ESP-IDF framework extension**, using the
same native factory pattern as PDL's LCD panel wrappers. It returns
`esp_err_t` and `esp_eth_phy_t`, rather than a portable PDL transport/class.
It requires ESP-IDF 5.5+ and the `esp_eth` component. The factory has a
different symbol from `esp_eth_phy_new_ip101()`, so both can coexist.

## Implemented protocol

The reference is the user-supplied Espressif `esp_eth_phy_ip101.c/.h`
(copyright 2025, Apache-2.0), checked against the local ESP-IDF 5.5.3
`esp_eth_phy_802_3` API. No independent data sheet revision or errata was
provided. The implementation limits chip-specific behavior to fields present
in that reference:

- Clause 22 SMI/MDIO, 5-bit PHY and register addresses, 16-bit registers
  transported in the mediator's `uint32_t` slots. The MAC owns wire ordering
  and MDC frequency; no I2C/SPI bus is created.
- ID OUI `0x90C3`, model `0x05`, any revision, validated after basic PHY init.
- Page control register `0x14`, bits 4:0; status page 16, register `0x1E`.
  Reserved page-control bits are preserved. Page 16 remains selected, matching
  the reference's behavior. Do not change register pages concurrently.
- Status bit 8 is link up; bits 2:0 encode 10/half (1), 100/half (2),
  10/full (5), 100/full (6). Unknown encodings on link-up return
  `ESP_ERR_INVALID_RESPONSE`, without sending notifications.
- On a link transition to up, partner register `0x05` bit 10 permits pause
  only in full duplex. Notifications occur in speed, duplex, pause, link
  order. A failed callback leaves the cached link unchanged for retry; earlier
  successful notifications may therefore repeat. Link-down does not read
  partner ability. As in the reference, mode changes without a link transition
  do not produce new notifications.
- Reset assertion defaults to 10000 us and post-reset settling to 10 ms when
  the corresponding config fields are zero. Positive caller values override
  them; `ESP_ETH_NO_POST_HW_RESET_DELAY` (-1) disables settling explicitly.
  Reset and negotiation timeouts must be nonzero (milliseconds).

Reset, power, autonegotiation, forced speed/duplex, loopback, pause advertising,
address detection and object deletion use ESP-IDF's IEEE 802.3 implementation.
Consequently lifecycle/repeated calls follow ESP-IDF semantics, rather than
PDL's `isInitialized()`/`Status` conventions. Attach a mediator through the
Ethernet framework before register operations. `init`/`get_link` reject a
missing mediator. On failed initialization, power-down is attempted if the
PHY address is known; cleanup failures are logged and the original error is
returned. Successful creation does not mean the physical chip was detected.

Interrupt configuration/status clearing, force-link registers and other
advanced vendor controls are intentionally omitted. Link changes are polled
by the Ethernet framework. MAC/RMII wiring, clock, PHY address straps, reset
pin, power and network interface/IP policy belong to the BSP/application.

## Construction, operation and teardown

Include the public header and supply a board-created MAC and PHY config.
`ETH_PHY_DEFAULT_CONFIG()` supplies SDK timeouts; select the address and reset
pin from your board, or use auto detection and `-1` for no reset GPIO.

```cpp
#include <esp_eth.h>
#include <pdl/drivers/eth/ip101/ip101.hpp>

// mac is a caller-owned esp_eth_mac_t* configured by the BSP.
// phy_config is a caller-provided eth_phy_config_t based on
// ETH_PHY_DEFAULT_CONFIG(), with the board's PHY address and reset GPIO.
esp_eth_phy_t *phy = nullptr;
esp_err_t error = pdl::eth::newIp101Phy(phy_config, &phy);
if (error != ESP_OK) {
    return error; // output was not modified
}

esp_eth_config_t ethernet_config = ETH_DEFAULT_CONFIG(mac, phy);
esp_eth_handle_t ethernet = nullptr;
error = esp_eth_driver_install(&ethernet_config, &ethernet);
if (error != ESP_OK) {
    ESP_ERROR_CHECK(phy->del(phy));
    return error; // caller still owns mac
}

// Attach esp_netif glue/event handlers here if networking is needed.
error = esp_eth_start(ethernet);
if (error != ESP_OK) {
    ESP_ERROR_CHECK(esp_eth_driver_uninstall(ethernet));
    ESP_ERROR_CHECK(phy->del(phy));
    return error;
}

// Normal operation: Ethernet's link timer polls the IP101-specific callback.
// Networking, DHCP and packet handling use the ordinary ESP-IDF APIs.

// Later, after the application has finished using the connection:
ESP_ERROR_CHECK(esp_eth_stop(ethernet));
// Detach/delete any esp_netif glue and event handlers before uninstalling.
ESP_ERROR_CHECK(esp_eth_driver_uninstall(ethernet)); // deinitializes/powers down PHY
ESP_ERROR_CHECK(phy->del(phy));
phy = nullptr;
// Delete mac only after its final use; neither this factory nor PHY del owns it.
```

The PHY must outlive the installed Ethernet driver. After uninstall, the
application must delete the PHY object explicitly. Serialize access through
the ESP-IDF framework; never delete an installed PHY or issue concurrent raw
MDIO transactions. A failed power-down cannot guarantee the physical device
is off; retain board-level recovery responsibility in the BSP.
