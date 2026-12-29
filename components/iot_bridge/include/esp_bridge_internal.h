/*
 * SPDX-FileCopyrightText: 2022-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <esp_err.h>
#include "esp_wifi.h"

#include "lwip/opt.h"
#include "lwip/err.h"
#include "lwip/sys.h"

typedef esp_err_t(*dns_change_cb_t)(esp_ip_addr_t *ip_info);
typedef esp_err_t(*dhcps_change_cb_t)(esp_ip_addr_t *ip_info);

#include "esp_bridge.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* Definitions for error constants. */
#define ESP_ERR_DUPLICATE_ADDITION    0x110   /*!< Netif was added repeatedly */

/**
 * @brief  Cause the TCP/IP stack to bring up an interface
 * This function is called automatically by default called from event handlers/actions
 *
 * @note This function is not normally used with Wi-Fi AP interface. If the AP interface is started, it is up.
 *
 * @param[in]  esp_netif Handle to esp-netif instance
 *
 * @return
 *     - ESP_OK
 *     - ESP_ERR_ESP_NETIF_IF_NOT_READY
 */
esp_err_t esp_netif_up(esp_netif_t *esp_netif);

/**
 * @brief  Create a netif interface and configure it.
 *
 * @param[in]  config netif configuration
 * @param[in]  ip_info Custom IP configuration, or NULL for automatic assignment.
 *                     For a DHCP server netif, the IP must be a valid host address (not a network or broadcast
 *                     address) and its subnet must fit within one RFC 1918 block.
 * @param[in]  mac custom mac address, if you choose to use the system to automatically assign, set NULL.
 * @param[in]  enable_dhcps whether to enable DHCP server
 *
 * @return
 *     - instance: create netif instance successfully
 *     - NULL: failed to create or configure the netif (e.g. invalid config/custom IP or exhausted LAN subnet pool)
 */
esp_netif_t *esp_bridge_create_netif(esp_netif_config_t *config, esp_netif_ip_info_t *ip_info, uint8_t mac[6], bool enable_dhcps);

/**
 * @brief  Add netif instance to the list.
 *
 * @param[in]  netif netif instance
 * @param[in]  dns_change_cb dns change callback
 * @param[in]  dhcps_change_cb reset Nic when netif IP was changed
 *
 * @return
 *     - ESP_OK: Add netif instance successfully
 *     - others: other failure occurred include netif duplicate addition or Out of memory
 */
#define esp_bridge_netif_list_add(netif, dns_change_cb, dhcps_change_cb) \
    _esp_bridge_netif_list_add(netif, dns_change_cb, dhcps_change_cb, COMMIT_ID)

esp_err_t _esp_bridge_netif_list_add(esp_netif_t *netif, dns_change_cb_t dns_change_cb, dhcps_change_cb_t dhcps_change_cb, const char *commit_id);

/**
 * @brief  Remove netif instance to the list.
 *
 * @param[in]  netif netif instance
 *
 * @return
 *     - ESP_OK: Remove netif instance successfully
 */
esp_err_t esp_bridge_netif_list_remove(esp_netif_t *netif);

/**
 * @brief Whether an IPv4 address is within an RFC 1918 private block allowed for LAN allocation.
 *
 * @param ipv4_net Address in network byte order, e.g. the value passed to esp_bridge_netif_network_segment_is_used() as segment base,
 *                  or htonl(bridge_ip_host + 1) for the DHCP client address to be assigned.
 */
bool esp_bridge_ipv4_is_private(uint32_t ipv4_net);

/**
 * @brief  Request to allocate an ip information that does not conflict with the existing netif ip network segment.
 *
 * @param[in]   netif   The netif for which to request IP (e.g. the DHCPS netif that will use this IP). Can be NULL.
 * @param[out]  ip_info ip information
 *
 * @return
 *     - ESP_OK: request ip successfully
 *     - ESP_FAIL: request ip failure
 */
esp_err_t esp_bridge_netif_request_ip(esp_netif_t *netif, esp_netif_ip_info_t *ip_info);

/**
 * @brief  Request to allocate an mac that does not conflict with the existing netif ip network segment.
 *
 * @param[out]  mac netif mac
 *
 * @return
 *     - ESP_OK: request mac successfully
 */
esp_err_t esp_bridge_netif_request_mac(uint8_t *mac);

/**
 * @brief  Synchronize the DNS of the data forwarding netifs after an external netif event.
 *
 * With CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF, the DNS of the current default netif is used and `external_netif` is ignored.
 * Otherwise the DNS of `external_netif` is used, and nothing is done if it is NULL.
 *
 * @param[in]  external_netif  external netif that triggered the event, can be NULL
 */
void esp_bridge_dns_sync(esp_netif_t *external_netif);

/**
 * @brief  Post an event to synchronize the DNS of the data forwarding netifs with the current default netif.
 *
 * Used where the default netif may not have been updated yet, e.g. in link up/down event handlers.
 * Does nothing if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF is disabled.
 */
void esp_bridge_dns_resync_post(void);

/**
 * @brief  Enable IPv4 NAPT on a data forwarding netif without disabling NAPT on other netifs.
 *
 * Unlike esp_netif_napt_enable(), which disables NAPT on all other interfaces by design,
 * this helper calls ip_napt_enable_netif() inside the lwIP TCPIP context via esp_netif_tcpip_exec()
 * so multiple data forwarding netifs (e.g. SoftAP + SPI/SDIO/ETH/USB) can use NAPT concurrently.
 *
 * @param[in]  netif  Handle to esp-netif instance
 *
 * @return
 *     - ESP_OK: NAPT enabled successfully
 *     - ESP_ERR_INVALID_ARG: netif is NULL
 *     - ESP_ERR_NOT_SUPPORTED: CONFIG_LWIP_IPV4_NAPT is not enabled
 *     - ESP_FAIL: underlying lwIP netif is unavailable or down
 */
esp_err_t esp_bridge_netif_napt_enable(esp_netif_t *netif);

#ifdef __cplusplus
}
#endif
