/*
 * SPDX-FileCopyrightText: 2022-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <time.h>
#include <string.h>
#include <sys/fcntl.h>
#include <sys/errno.h>
#include <sys/unistd.h>
#include <sys/select.h>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_system.h"
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(4, 4, 0)
#include "esp_mac.h"
#endif

#include "lwip/inet.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#if CONFIG_LWIP_IPV4_NAPT
#include "lwip/lwip_napt.h"
#endif
#include "esp_netif_net_stack.h"
#include "dhcpserver/dhcpserver.h"

#include "esp_bridge.h"
#include "esp_bridge_wifi.h"
#include "esp_bridge_internal.h"

#define NVS_NAMESPACE "netif_ip_info"
#define NVS_KEY_NET_SEGMENT_PREFIX "net_seg_prefix"

ESP_EVENT_DEFINE_BASE(BRIDGE_EVENT);

// DHCP_Server has to be enabled for this netif
#define DHCPS_NETIF_ID(netif) (ESP_NETIF_DHCP_SERVER & esp_netif_get_flags(netif))
#define DHCPC_NETIF_ID(netif) (ESP_NETIF_DHCP_CLIENT & esp_netif_get_flags(netif))

#define NET_SEGMENT_IP_PREFIX_DEFAULT_IP        0xC0A80000
#define NET_SEGMENT_IP_PREFIX_DEFAULT_NETMASK   0xFFFFFF00
typedef struct bridge_netif {
    esp_netif_t *netif;
    dns_change_cb_t dns_change_cb;
    dhcps_change_cb_t dhcps_change_cb;
    struct bridge_netif *next;
    bool conflict_check;
} bridge_netif_t;

static const char *TAG = "bridge_common";
static bridge_netif_t *bridge_link = NULL;

static esp_netif_ip_info_t net_segment_ip_prefix = {
    .ip = { .addr = htonl(NET_SEGMENT_IP_PREFIX_DEFAULT_IP) },
    .netmask = { .addr = htonl(NET_SEGMENT_IP_PREFIX_DEFAULT_NETMASK) }
};
static bool net_segment_loaded_from_nvs = false;

static esp_err_t bridge_net_segment_save_to_nvs(void)
{
    nvs_handle_t nvs_h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_blob(nvs_h, NVS_KEY_NET_SEGMENT_PREFIX, &net_segment_ip_prefix, sizeof(esp_netif_ip_info_t));
    if (err == ESP_OK) {
        err = nvs_commit(nvs_h);
    }
    nvs_close(nvs_h);
    return err;
}

static esp_err_t bridge_net_segment_load_from_nvs(esp_netif_ip_info_t *prefix)
{
    nvs_handle_t nvs_h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_h);
    if (err != ESP_OK) {
        return err;
    }
    esp_netif_ip_info_t tmp;
    size_t len = sizeof(tmp);
    err = nvs_get_blob(nvs_h, NVS_KEY_NET_SEGMENT_PREFIX, &tmp, &len);
    nvs_close(nvs_h);
    if (err == ESP_ERR_NVS_INVALID_LENGTH || (err == ESP_OK && len != sizeof(tmp))) {
        ESP_LOGW(TAG, "Invalid net segment size: %zu (expected %zu)", len, sizeof(tmp));
        return ESP_ERR_INVALID_SIZE;
    }
    if (err != ESP_OK) {
        return err;
    }
    *prefix = tmp;
    return ESP_OK;
}

esp_err_t esp_bridge_netif_update_cb(esp_netif_t *netif, dns_change_cb_t dns_change_cb, dhcps_change_cb_t dhcps_change_cb)
{
    bridge_netif_t *current = bridge_link;

    while (current) {
        if (current->netif == netif) {
            break;
        }

        current = current->next;
    }

    if (current == NULL) {
        ESP_LOGE(TAG, "netif not found");
        return ESP_ERR_NOT_FOUND;
    }

    current->dns_change_cb = dns_change_cb;
    current->dhcps_change_cb = dhcps_change_cb;

    ESP_LOGI(TAG, "Update netif %s cb\r\n", esp_netif_get_desc(netif));
    return ESP_OK;
}

esp_err_t _esp_bridge_netif_list_add(esp_netif_t *netif, dns_change_cb_t dns_change_cb, dhcps_change_cb_t dhcps_change_cb, const char *commit_id)
{
    bridge_netif_t *new = bridge_link;
    bridge_netif_t *tail = NULL;

    while (new) {
        if (new->netif == netif) {
            return ESP_ERR_DUPLICATE_ADDITION;
        }

        tail = new;
        new = new->next;
    }

    // not found, create a new
    new = (bridge_netif_t *)calloc(1, sizeof(bridge_netif_t));

    if (new == NULL) {
        ESP_LOGE(TAG, "netif list add fail");
        return ESP_ERR_NO_MEM;
    }

    printf("Add netif %s with %s(commit id)\r\n", esp_netif_get_desc(netif), commit_id);
    new->netif = netif;
    new->dns_change_cb = dns_change_cb;
    new->dhcps_change_cb = dhcps_change_cb;
    new->conflict_check = true;
    new->next = NULL;

    if (tail == NULL) { // the first one
        bridge_link = new;
    } else {
        tail->next = new;
    }

#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF && CONFIG_LWIP_FALLBACK_DNS_SERVER_SUPPORT
    // The global fallback DNS is overwritten by the per-netif one whenever the default netif changes
    if (DHCPC_NETIF_ID(netif)) {
        esp_netif_dns_info_t fallback_dns = {0};
        fallback_dns.ip.u_addr.ip4.addr = ipaddr_addr(CONFIG_LWIP_FALLBACK_DNS_SERVER_ADDRESS);
        fallback_dns.ip.type = ESP_IPADDR_TYPE_V4;
        if (fallback_dns.ip.u_addr.ip4.addr != IPADDR_NONE && fallback_dns.ip.u_addr.ip4.addr != IPADDR_ANY) {
            esp_netif_set_dns_info(netif, ESP_NETIF_DNS_FALLBACK, &fallback_dns);
        }
    }
#endif

    ESP_LOGI(TAG, "netif list add success");

    return ESP_OK;
}

esp_err_t esp_bridge_netif_list_remove(esp_netif_t *netif)
{
    bridge_netif_t *current = bridge_link;
    bridge_netif_t *prev = NULL;

    while (current) {
        if (current->netif == netif) {
            if (prev == NULL) {
                bridge_link = bridge_link->next;
            } else {
                prev->next = current->next;
            }

            free(current);
            break;
        }

        prev = current;
        current = current->next;
    }

    return ESP_OK;
}

static __inline__ bool subnet_mask_is_valid(uint32_t mask)
{
    mask = ntohl(mask);
    if (mask == 0 || mask >= 0xFFFFFFFE) {
        return false;
    }

    if (((mask - 1) | mask) != 0xFFFFFFFF) {
        return false;
    }
    return true;
}

static __inline__ bool subnet_ip_is_valid(uint32_t mask, uint32_t ip)
{
    if (ip == 0) {
        return false;
    }

    mask = ntohl(mask);
    ip = ntohl(ip);
    uint32_t start_ip = ip & mask;
    uint32_t end_ip = start_ip | ~mask;

    if (ip == end_ip || ip != start_ip) {
        return false;
    }

    return true;
}

static __inline__ bool subnet_host_ip_is_valid(uint32_t mask, uint32_t ip)
{
    mask = ntohl(mask);
    ip = ntohl(ip);
    uint32_t net_lo = ip & mask;
    uint32_t net_hi = net_lo | ~mask;

    return (ip != net_lo) && (ip != net_hi);
}

typedef struct {
    uint32_t lo;
    uint32_t hi;
} ipv4_host_span_t;

/* Both the network and broadcast addresses must be in the same RFC 1918 block. */
static const ipv4_host_span_t *ipv4_private_block(uint32_t ip_host, uint32_t mask_host)
{
    static const ipv4_host_span_t blocks[] = {
        { 0x0A000000U, 0x0AFFFFFFU }, /* 10.0.0.0/8 */
        { 0xAC100000U, 0xAC1FFFFFU }, /* 172.16.0.0/12 */
        { 0xC0A80000U, 0xC0A8FFFFU }, /* 192.168.0.0/16 */
    };
    const uint32_t net_lo = ip_host & mask_host;
    const uint32_t net_hi = net_lo | ~mask_host;

    for (size_t i = 0; i < sizeof(blocks) / sizeof(blocks[0]); i++) {
        if (net_lo >= blocks[i].lo && net_hi <= blocks[i].hi) {
            return &blocks[i];
        }
    }
    return NULL;
}

static const ipv4_host_span_t *validate_net_segment_prefix(const esp_netif_ip_info_t *ip_info)
{
    if (!subnet_mask_is_valid(ip_info->netmask.addr)) {
        ESP_LOGE(TAG, "Invalid prefix netmask " IPSTR ": must be contiguous and between /1 and /30",
                 IP2STR(&ip_info->netmask));
        return NULL;
    }

    if (!subnet_ip_is_valid(ip_info->netmask.addr, ip_info->ip.addr)) {
        ESP_LOGE(TAG, "Invalid prefix " IPSTR "/" IPSTR ": must be a network address (host bits must be 0)",
                 IP2STR(&ip_info->ip), IP2STR(&ip_info->netmask));
        return NULL;
    }

    const ipv4_host_span_t *block = ipv4_private_block(ntohl(ip_info->ip.addr), ntohl(ip_info->netmask.addr));
    if (!block) {
        ESP_LOGE(TAG, "Prefix subnet " IPSTR "/" IPSTR " must be within an RFC 1918 block",
                 IP2STR(&ip_info->ip), IP2STR(&ip_info->netmask));
    }
    return block;
}

const esp_netif_ip_info_t * esp_bridge_netif_get_net_segment_ip_prefix(void)
{
    if (!net_segment_loaded_from_nvs) {
        esp_netif_ip_info_t saved;
        net_segment_loaded_from_nvs = true;
        esp_err_t err = bridge_net_segment_load_from_nvs(&saved);
        if (err == ESP_OK) {
            if (validate_net_segment_prefix(&saved)) {
                net_segment_ip_prefix = saved;
                ESP_LOGI(TAG, "Loaded net segment from NVS: " IPSTR "/" IPSTR,
                         IP2STR(&net_segment_ip_prefix.ip), IP2STR(&net_segment_ip_prefix.netmask));
            } else {
                ESP_LOGW(TAG, "Ignoring invalid net segment in NVS, falling back to default " IPSTR "/" IPSTR,
                         IP2STR(&net_segment_ip_prefix.ip), IP2STR(&net_segment_ip_prefix.netmask));
            }
        } else if (err == ESP_ERR_INVALID_SIZE || err == ESP_ERR_NVS_INVALID_LENGTH) {
            ESP_LOGW(TAG, "Ignoring malformed net segment in NVS, falling back to default " IPSTR "/" IPSTR,
                     IP2STR(&net_segment_ip_prefix.ip), IP2STR(&net_segment_ip_prefix.netmask));
        }
    }
    return &net_segment_ip_prefix;
}

esp_err_t esp_bridge_netif_set_net_segment_ip_prefix(esp_netif_ip_info_t *ip_info, bool save_to_nvs)
{
    bool need_set_ip = false;
    if (!ip_info || !validate_net_segment_prefix(ip_info)) {
        return ESP_ERR_INVALID_ARG;
    }

    (void)esp_bridge_netif_get_net_segment_ip_prefix();

    uint32_t new_start_host = ntohl(ip_info->ip.addr) & ntohl(ip_info->netmask.addr);
    uint32_t new_end_host = new_start_host | ~ntohl(ip_info->netmask.addr);
    uint32_t old_ip_host = ntohl(net_segment_ip_prefix.ip.addr);
    if ((net_segment_ip_prefix.netmask.addr != ip_info->netmask.addr)
            || (old_ip_host < new_start_host)
            || (old_ip_host > new_end_host)) {
        need_set_ip = true;
    }

    net_segment_ip_prefix.ip.addr = ip_info->ip.addr;
    net_segment_ip_prefix.netmask.addr = ip_info->netmask.addr;

    ESP_LOGI(TAG, "IP Address Prefix:" IPSTR, IP2STR(&net_segment_ip_prefix.ip));
    ESP_LOGI(TAG, "IP Netmask:" IPSTR, IP2STR(&net_segment_ip_prefix.netmask));

    if (need_set_ip) {
        bridge_netif_t *p = bridge_link;
        while (p) {
            if (DHCPS_NETIF_ID(p->netif)) {
                esp_netif_ip_info_t allocate_ip_info;
                memset(&allocate_ip_info, 0x0, sizeof(esp_netif_ip_info_t));
                if (esp_bridge_netif_request_ip(p->netif, &allocate_ip_info) == ESP_OK) {
                    esp_bridge_netif_set_ip_info(p->netif, &allocate_ip_info, true, true);
                } else {
                    ESP_LOGE(TAG, "ip reallocate fail");
                }
            }
            p = p->next;
        }
    }

    if (save_to_nvs) {
        if (bridge_net_segment_save_to_nvs() != ESP_OK) {
            ESP_LOGW(TAG, "Failed to save net segment to NVS");
        }
    }

    return ESP_OK;
}

static bool esp_bridge_netif_network_segment_is_valid(esp_netif_ip_info_t *ip_info)
{
    if (!ip_info) {
        return false;
    }
    uint32_t start_ip = 0;
    uint32_t end_ip = 0;
    uint32_t subnet_size = 0;
    const esp_netif_ip_info_t *ip_prefix = esp_bridge_netif_get_net_segment_ip_prefix();

    if (ip_info->netmask.addr != ip_prefix->netmask.addr) {
        return false;
    }

    if (esp_bridge_netif_get_network_segment_info(&start_ip, &end_ip, &subnet_size) != ESP_OK) {
        return false;
    }

    if (ntohl(ip_info->ip.addr) < start_ip || ntohl(ip_info->ip.addr) > end_ip) {
        return false;
    }

    if (!subnet_host_ip_is_valid(ip_info->netmask.addr, ip_info->ip.addr)) {
        return false;
    }

    return true;
}

static bool esp_bridge_netif_network_segment_is_used(esp_netif_t *netif, uint32_t ip)
{
    bridge_netif_t *p = bridge_link;
    const ip4_addr_t dest = {
        .addr = ip
    };
    const esp_netif_ip_info_t * ip_prefix = esp_bridge_netif_get_net_segment_ip_prefix();
    ip4_addr_t segment_mask;
    segment_mask.addr = ip_prefix->netmask.addr;
    while (p) {
        if (netif && p->netif == netif) {
            p = p->next;
            continue;
        }
        struct netif *lwip_netif = esp_netif_get_netif_impl(p->netif);
        if (lwip_netif && ip4_addr_netcmp(&dest, netif_ip4_addr(lwip_netif), &segment_mask)) {
            return true;
        }
        p = p->next;
    }
    return false;
}

typedef bool (*esp_bridge_network_segment_custom_check_cb_t)(uint32_t ip);

typedef struct esp_bridge_network_segment_custom_check_type {
    esp_bridge_network_segment_custom_check_cb_t custom_check_cb;
    struct esp_bridge_network_segment_custom_check_type *next;
} esp_bridge_network_segment_custom_check_t;
static esp_bridge_network_segment_custom_check_t *custom_check_list;

bool esp_bridge_network_segment_check_register(bool (*custom_check_cb)(uint32_t ip))
{
    esp_bridge_network_segment_custom_check_t *list = (esp_bridge_network_segment_custom_check_t *)malloc(sizeof(esp_bridge_network_segment_custom_check_t));

    if (list) {
        memset(list, 0x0, sizeof(esp_bridge_network_segment_custom_check_t));
        list->custom_check_cb = custom_check_cb;
        list->next = custom_check_list;
        custom_check_list = list;
    }

    return true;
}

esp_err_t esp_bridge_netif_get_network_segment_info(uint32_t *start_ip, uint32_t *end_ip, uint32_t *subnet_size)
{
    const esp_netif_ip_info_t *ip_prefix = esp_bridge_netif_get_net_segment_ip_prefix();
    const ipv4_host_span_t *block = validate_net_segment_prefix(ip_prefix);
    if (!block) {
        return ESP_ERR_INVALID_ARG;
    }

    const uint32_t ip_host = ntohl(ip_prefix->ip.addr);
    if (start_ip) {
        *start_ip = ip_host;
    }
    if (end_ip) {
        /* Preserve smaller aligned pools, but never extend past the private block. */
        const uint32_t aligned_end = ip_host | ((1U << __builtin_ctz(ip_host)) - 1U);
        *end_ip = aligned_end < block->hi ? aligned_end : block->hi;
    }
    if (subnet_size) {
        *subnet_size = ~ntohl(ip_prefix->netmask.addr) + 1U;
    }

    return ESP_OK;
}

bool esp_bridge_ipv4_is_private(uint32_t ipv4_net)
{
    return ipv4_private_block(ntohl(ipv4_net), UINT32_MAX) != NULL;
}

esp_err_t esp_bridge_netif_request_ip(esp_netif_t *netif, esp_netif_ip_info_t *ip_info)
{
    bool ip_segment_is_used = true;

    uint32_t start_ip = 0;
    uint32_t end_ip = 0;
    uint32_t subnet_size = 0;
    if (esp_bridge_netif_get_network_segment_info(&start_ip, &end_ip, &subnet_size) != ESP_OK) {
        return ESP_ERR_INVALID_STATE;
    }

    for (uint32_t bridge_ip_host = start_ip; (bridge_ip_host >= start_ip) && (bridge_ip_host <= end_ip); bridge_ip_host += subnet_size) {
        const uint32_t client_ip_net = htonl(bridge_ip_host + 1U);
        uint32_t bridge_ip_net = htonl(bridge_ip_host);
        esp_bridge_network_segment_custom_check_t *list = custom_check_list;
        if (!esp_bridge_ipv4_is_private(client_ip_net)) {
            continue;
        }
        ip_segment_is_used = esp_bridge_netif_network_segment_is_used(netif, bridge_ip_net);
        while (!ip_segment_is_used && list) {
            ip_segment_is_used = list->custom_check_cb(bridge_ip_net);
            list = list->next;
        }

        if (!ip_segment_is_used) {
            ip_info->ip.addr = htonl(bridge_ip_host + 1);
            ip_info->gw.addr = ip_info->ip.addr;
            ip_info->netmask.addr = net_segment_ip_prefix.netmask.addr;
            ESP_LOGI(TAG, "IP Address:" IPSTR, IP2STR(&ip_info->ip));
            ESP_LOGI(TAG, "GW Address:" IPSTR, IP2STR(&ip_info->gw));
            ESP_LOGI(TAG, "NM Address:" IPSTR, IP2STR(&ip_info->netmask));

            return ESP_OK;
        }
    }

    return ESP_FAIL;
}

static bool esp_bridge_netif_mac_is_used(uint8_t mac[6])
{
    bridge_netif_t *p = bridge_link;
    uint8_t netif_mac[6] = { 0 };

    while (p) {
        esp_netif_get_mac(p->netif, netif_mac);

        if (!memcmp(netif_mac, mac, sizeof(netif_mac))) {
            return true;
        }

        p = p->next;
    }

    return false;
}

esp_err_t esp_bridge_netif_request_mac(uint8_t *mac)
{
    uint8_t netif_mac[6] = { 0 };
#if CONFIG_SOC_WIFI_SUPPORTED
    esp_read_mac(netif_mac, ESP_MAC_WIFI_STA);
#elif CONFIG_SOC_EMAC_SUPPORTED
    esp_read_mac(netif_mac, ESP_MAC_ETH);
#else
    esp_read_mac(netif_mac, ESP_MAC_EFUSE_FACTORY);
#endif

    while (1) {
        if (!esp_bridge_netif_mac_is_used(netif_mac)) {
            break;
        }

        if (netif_mac[5] != 0xff) {
            if (netif_mac[4] != 0xff) {
                netif_mac[3] += 1;
            }

            netif_mac[4] += 1;
        }

        netif_mac[5] += 1;
    }

    memcpy(mac, netif_mac, sizeof(netif_mac));
    ESP_LOGI("mac select", "MAC "MACSTR"", MAC2STR(mac));
    return ESP_OK;
}

esp_err_t esp_bridge_netif_network_segment_conflict_update(esp_netif_t *esp_netif)
{
    if (esp_netif && !DHCPC_NETIF_ID(esp_netif)) {
        return ESP_ERR_INVALID_ARG;
    }

    bridge_netif_t *dhcpc_netif = bridge_link;

    while (dhcpc_netif) {
        while(dhcpc_netif && !DHCPC_NETIF_ID(dhcpc_netif->netif)) {
            dhcpc_netif = dhcpc_netif->next;
        }

        if (!esp_netif || (dhcpc_netif && dhcpc_netif->netif == esp_netif)) {
            break;
        }
        dhcpc_netif = dhcpc_netif->next;
    }

    while (dhcpc_netif) {
        esp_netif_ip_info_t netif_ip;
        esp_netif_ip_info_t allocate_ip_info;
        esp_ip_addr_t esp_ip_addr_info;
        esp_ip4_addr_t netmask = { .addr = 0 };

        struct netif * lwip_netif = esp_netif_get_netif_impl(dhcpc_netif->netif);
        if (lwip_netif) {
            netmask.addr = netif_ip4_netmask(lwip_netif)->addr;
        }

        // Skip if we can't get valid netmask
        if (netmask.addr == 0) {
            ESP_LOGW(TAG, "Failed to get netmask for netif [%s], skipping conflict check",
                     esp_netif_get_ifkey(dhcpc_netif->netif));
            goto next_netif;
        }

        bool ip_segment_is_used = false;

        memset(&allocate_ip_info, 0x0, sizeof(esp_netif_ip_info_t));

        bridge_netif_t *p = bridge_link; // Reset p for each dhcpc_netif iteration

        while (p) {
            if ((dhcpc_netif->netif != p->netif) && DHCPS_NETIF_ID(p->netif) && p->conflict_check) { /* DHCP_Server has to be enabled for this netif */
                esp_netif_get_ip_info(dhcpc_netif->netif, &allocate_ip_info);
                esp_netif_get_ip_info(p->netif, &netif_ip);

                esp_bridge_network_segment_custom_check_t* list = custom_check_list;
                while (list) {
                    ip_segment_is_used = list->custom_check_cb(netif_ip.ip.addr);
                    list = list->next;
                }

                uint32_t current_mask = 0;
                lwip_netif = esp_netif_get_netif_impl(p->netif);
                if (lwip_netif) {
                    current_mask = netif_ip4_netmask(lwip_netif)->addr;
                }
                esp_ip4_addr_t valid_netmask = { .addr = netmask.addr & current_mask };

                bool netcmp = ip4_addr_netcmp(&netif_ip.ip, &allocate_ip_info.ip, &valid_netmask);
                /* The checked network segment does not conflict with the external netif */
                /* And the same ip net segment is not be used by other external netifs */
                if ((!netcmp) && !ip_segment_is_used) {
                    p = p->next;
                    continue;
                }

                if (esp_bridge_netif_request_ip(p->netif, &allocate_ip_info) != ESP_OK) {
                    ESP_LOGE(TAG, "ip reallocate fail");
                    return ESP_FAIL;
                }

                if (esp_netif_dhcps_stop(p->netif) != ESP_OK) {
                    ESP_LOGE(TAG, "dhcps stop fail");
                    return ESP_FAIL;
                }
                esp_netif_set_ip_info(p->netif, &allocate_ip_info);
                if (esp_netif_dhcps_start(p->netif) != ESP_OK) {
                    ESP_LOGE(TAG, "dhcps start fail");
                    return ESP_FAIL;
                }

                esp_ip_addr_info.type = ESP_IPADDR_TYPE_V4;
                esp_ip_addr_info.u_addr.ip4.addr = allocate_ip_info.ip.addr;

                if (p->dhcps_change_cb) {
                    p->dhcps_change_cb(&esp_ip_addr_info);
                }

                break;
            }
            p = p->next;
        }

next_netif:
        if (esp_netif) {
            break;
        }

        do {
            dhcpc_netif = dhcpc_netif->next;
        } while(dhcpc_netif && !DHCPC_NETIF_ID(dhcpc_netif->netif));
    }
    return ESP_OK;
}

#if CONFIG_LWIP_IPV4_NAPT
static esp_err_t bridge_napt_enable_cb(void *ctx)
{
    struct netif *lwip_netif = esp_netif_get_netif_impl((esp_netif_t *)ctx);
    if (!lwip_netif) {
        return ESP_FAIL;
    }

    return ip_napt_enable_netif(lwip_netif, 1) ? ESP_OK : ESP_FAIL;
}
#endif

esp_err_t esp_bridge_netif_napt_enable(esp_netif_t *netif)
{
    if (!netif) {
        return ESP_ERR_INVALID_ARG;
    }

#if CONFIG_LWIP_IPV4_NAPT
    esp_err_t err = esp_netif_tcpip_exec(bridge_napt_enable_cb, netif);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to enable NAPT on %s: %s",
                 esp_netif_get_ifkey(netif), esp_err_to_name(err));
    }
    return err;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_netif_t* esp_bridge_create_netif(esp_netif_config_t* config, esp_netif_ip_info_t* custom_ip_info, uint8_t custom_mac[6], bool enable_dhcps)
{
    if (!config || !config->base) {
        return NULL;
    }

    esp_netif_ip_info_t allocate_ip_info = { 0 };
    uint8_t allocate_mac[6] = { 0 };
    if (custom_ip_info && (config->base->flags & ESP_NETIF_DHCP_SERVER)) {
        if (!subnet_mask_is_valid(custom_ip_info->netmask.addr)) {
            ESP_LOGE(TAG, "Invalid custom LAN netmask " IPSTR ": must be contiguous and between /1 and /30",
                     IP2STR(&custom_ip_info->netmask));
            return NULL;
        }
        if (!subnet_host_ip_is_valid(custom_ip_info->netmask.addr, custom_ip_info->ip.addr)) {
            ESP_LOGE(TAG, "Invalid custom LAN IP " IPSTR "/" IPSTR ": must be a host address (not network or broadcast)",
                     IP2STR(&custom_ip_info->ip), IP2STR(&custom_ip_info->netmask));
            return NULL;
        }
        if (!ipv4_private_block(ntohl(custom_ip_info->ip.addr), ntohl(custom_ip_info->netmask.addr))) {
            ESP_LOGE(TAG, "Custom LAN subnet " IPSTR "/" IPSTR " must be within an RFC 1918 block",
                     IP2STR(&custom_ip_info->ip), IP2STR(&custom_ip_info->netmask));
            return NULL;
        }
    }
    if (!custom_ip_info && enable_dhcps) {
        if (esp_bridge_netif_request_ip(NULL, &allocate_ip_info) != ESP_OK) {
            ESP_LOGE(TAG, "No available LAN subnet");
            return NULL;
        }
        custom_ip_info = &allocate_ip_info;
    }
    esp_netif_t* netif = esp_netif_new(config);
    assert(netif);

    esp_netif_dhcps_stop(netif);
    if (custom_ip_info) {
        esp_netif_set_ip_info(netif, custom_ip_info);
    }

    if (custom_mac) { // Custom MAC
        ESP_ERROR_CHECK(esp_netif_set_mac(netif, custom_mac));
    } else {
        if (enable_dhcps) {
            esp_bridge_netif_request_mac(allocate_mac);
            esp_netif_set_mac(netif, allocate_mac);
        }
    }
    // Start the netif in a manual way, no need for events
    esp_netif_action_start(netif, NULL, 0, NULL);
    esp_netif_up(netif);

    if (enable_dhcps) {
        esp_netif_dns_info_t dns;
        dns.ip.u_addr.ip4.addr = ipaddr_addr(CONFIG_BRIDGE_STATIC_DNS_SERVER_MAIN);
        dns.ip.type = IPADDR_TYPE_V4;
        dhcps_offer_t dhcps_dns_value = OFFER_DNS;
        ESP_ERROR_CHECK(esp_netif_dhcps_option(netif, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &dhcps_dns_value, sizeof(dhcps_dns_value)));
        ESP_ERROR_CHECK(esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns));
        ESP_ERROR_CHECK(esp_netif_dhcps_start(netif));
    }

    return netif;
}

static void esp_bridge_update_data_forwarding_netif_dns_info(esp_netif_t *data_forwarding_netif, esp_netif_dns_info_t *dns_info)
{
    if (!data_forwarding_netif) {
        return;
    }

    esp_netif_dns_info_t old_dns_info = {0};
    esp_netif_get_dns_info(data_forwarding_netif, ESP_NETIF_DNS_MAIN, &old_dns_info);
    if (old_dns_info.ip.u_addr.ip4.addr == dns_info->ip.u_addr.ip4.addr) {
        return;
    }
    ESP_ERROR_CHECK(esp_netif_set_dns_info(data_forwarding_netif, ESP_NETIF_DNS_MAIN, dns_info));
    ESP_LOGI(TAG, "[%-12s]Name Server1: " IPSTR, esp_netif_get_ifkey(data_forwarding_netif), IP2STR(&dns_info->ip.u_addr.ip4));

    bridge_netif_t *p = bridge_link;
    while (p) {
        if (p->netif == data_forwarding_netif) {
            if (p->dns_change_cb) {
                p->dns_change_cb(NULL);
            }
            break;
        }
        p = p->next;
    }
}

esp_err_t esp_bridge_update_dns_info(esp_netif_t *external_netif, esp_netif_t *data_forwarding_netif)
{
    esp_netif_dns_info_t dns_info = {0};
    if (external_netif) {
        esp_netif_get_dns_info(external_netif, ESP_NETIF_DNS_MAIN, &dns_info);
    }
    if (dns_info.ip.u_addr.ip4.addr == 0) {
        dns_info.ip.u_addr.ip4.addr = ipaddr_addr(CONFIG_BRIDGE_STATIC_DNS_SERVER_MAIN);
        dns_info.ip.type = IPADDR_TYPE_V4;
    }

    if (data_forwarding_netif) {
        esp_bridge_update_data_forwarding_netif_dns_info(data_forwarding_netif, &dns_info);
    } else {
#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SOFTAP)
        esp_bridge_update_data_forwarding_netif_dns_info(esp_bridge_get_softap_netif(), &dns_info);
#endif
#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SDIO)
        esp_bridge_update_data_forwarding_netif_dns_info(esp_bridge_get_sdio_netif(IOT_BRIDGE_NETIF_LAN), &dns_info);
#endif
#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SPI)
        esp_bridge_update_data_forwarding_netif_dns_info(esp_bridge_get_spi_netif(IOT_BRIDGE_NETIF_LAN), &dns_info);
#endif
#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_ETHERNET) || defined(CONFIG_BRIDGE_NETIF_ETHERNET_AUTO_WAN_OR_LAN)
        esp_bridge_update_data_forwarding_netif_dns_info(esp_bridge_get_eth_netif(IOT_BRIDGE_NETIF_LAN), &dns_info);
#endif
#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_USB)
        esp_bridge_update_data_forwarding_netif_dns_info(esp_bridge_get_usb_netif(), &dns_info);
#endif
    }
    return ESP_OK;
}

#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
static void esp_bridge_dns_resync(void)
{
    esp_netif_t *default_netif = esp_netif_get_default_netif();
    if (default_netif && DHCPS_NETIF_ID(default_netif)) {
        default_netif = NULL;
    }

    if (default_netif) {
        // Per-netif DNS of the default netif is not written to the global DNS on DHCP renew or after dhcpc start
        const esp_netif_dns_type_t types[] = { ESP_NETIF_DNS_MAIN, ESP_NETIF_DNS_BACKUP };
        for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
            esp_netif_dns_info_t dns = {0};
            if (esp_netif_get_dns_info(default_netif, types[i], &dns) == ESP_OK
                    && dns.ip.type == ESP_IPADDR_TYPE_V4 && dns.ip.u_addr.ip4.addr != 0) {
                esp_netif_set_dns_info(default_netif, types[i], &dns);
            }
        }
    }

    esp_bridge_update_dns_info(default_netif, NULL);
}
#endif

void esp_bridge_dns_sync(esp_netif_t *external_netif)
{
#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
    (void)external_netif;
    esp_bridge_dns_resync();
#else
    if (external_netif) {
        esp_bridge_update_dns_info(external_netif, NULL);
    }
#endif
}

void esp_bridge_dns_resync_post(void)
{
#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
    bridge_dns_update_event_data_t data = {.esp_netif = NULL};
    esp_err_t err = esp_event_post(BRIDGE_EVENT, BRIDGE_EVENT_ID_DNS_UPDATE, &data, sizeof(data), 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "BRIDGE_EVENT DNS_UPDATE post err: %s", esp_err_to_name(err));
    }
#endif
}

static void bridge_dns_update_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg;
    (void)event_base;
    if (event_id != BRIDGE_EVENT_ID_DNS_UPDATE || event_data == NULL) {
        return;
    }
    const bridge_dns_update_event_data_t *d = (const bridge_dns_update_event_data_t *)event_data;
    esp_bridge_dns_sync(d->esp_netif);
}

void dhcp_dns_update_customer_cb(struct netif *netif, void *param)
{
    (void)param;
    if (netif == NULL) {
        return;
    }
    esp_netif_t *esp_netif = esp_netif_get_handle_from_netif_impl(netif);
    if (esp_netif == NULL) {
        ESP_LOGW(TAG, "dhcp_dns_update_customer_cb: no esp_netif for lwIP netif %p", (void *)netif);
        return;
    }
    bridge_dns_update_event_data_t data = {.esp_netif = esp_netif};
    // Runs in the lwIP thread: blocking on a full event queue may deadlock against handlers calling esp_netif APIs
    esp_err_t err = esp_event_post(BRIDGE_EVENT, BRIDGE_EVENT_ID_DNS_UPDATE, &data, sizeof(data), 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "BRIDGE_EVENT DNS_UPDATE post err: %s", esp_err_to_name(err));
    }
}

static void bridge_conflict_check_key(const char *name, char key[NVS_KEY_NAME_MAX_SIZE])
{
    snprintf(key, NVS_KEY_NAME_MAX_SIZE, "%.8s_check", name);
}

esp_err_t esp_bridge_save_ip_info_to_nvs(const char *name, esp_netif_ip_info_t *ip_info, bool conflict_check)
{
    if (!name || !ip_info) {
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t nvs_handle;
    esp_err_t err;

    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to open NVS namespace");
        return err;
    }

    err = nvs_set_blob(nvs_handle, name, ip_info, sizeof(esp_netif_ip_info_t));
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to save IP info to NVS");
        nvs_close(nvs_handle);
        return err;
    }

    char conflict_check_name[NVS_KEY_NAME_MAX_SIZE];
    bridge_conflict_check_key(name, conflict_check_name);
    err = nvs_set_u8(nvs_handle, conflict_check_name, conflict_check);
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to save IP info to NVS");
        nvs_close(nvs_handle);
        return err;
    }

    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to commit NVS changes");
        nvs_close(nvs_handle);
        return err;
    }

    nvs_close(nvs_handle);

    return ESP_OK;
}

esp_err_t esp_bridge_load_ip_info_from_nvs(const char *name, esp_netif_ip_info_t *ip_info, bool *conflict_check)
{
    if (!name || !ip_info || !conflict_check) {
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t nvs_handle;
    esp_err_t err;

    err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to open NVS namespace");
        return err;
    }

    esp_netif_ip_info_t tmp;
    size_t required_size = sizeof(tmp);
    err = nvs_get_blob(nvs_handle, name, &tmp, &required_size);
    if (err == ESP_ERR_NVS_INVALID_LENGTH || (err == ESP_OK && required_size != sizeof(tmp))) {
        ESP_LOGW(TAG, "Invalid IP info size for %s: %zu (expected %zu)", name, required_size, sizeof(tmp));
        nvs_close(nvs_handle);
        return ESP_ERR_INVALID_SIZE;
    }
    if (err != ESP_OK) {
        ESP_LOGD("NVS", "Failed to read IP info from NVS");
        nvs_close(nvs_handle);
        return err;
    }

    char conflict_check_name[NVS_KEY_NAME_MAX_SIZE];
    uint8_t value = 0;
    bridge_conflict_check_key(name, conflict_check_name);
    err = nvs_get_u8(nvs_handle, conflict_check_name, &value);
    nvs_close(nvs_handle);

    *ip_info = tmp;
    if (err != ESP_OK) {
        ESP_LOGD("NVS", "Failed to read conflict_check from NVS");
        *conflict_check = true;
    } else {
        *conflict_check = value;
    }
    return ESP_OK;
}

esp_err_t esp_bridge_erase_ip_info_from_nvs(const char *name)
{
    nvs_handle_t nvs_handle;
    esp_err_t err;

    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to open NVS namespace");
        return err;
    }

    err = nvs_erase_key(nvs_handle, name);
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to erase IP info from NVS");
        nvs_close(nvs_handle);
        return err;
    }

    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE("NVS", "Failed to commit NVS changes");
        nvs_close(nvs_handle);
        return err;
    }

    nvs_close(nvs_handle);

    return ESP_OK;
}

static esp_err_t esp_bridge_netif_set_dns_server(esp_netif_t *netif, uint32_t addr, esp_netif_dns_type_t type)
{
    if (!netif) {
        return ESP_FAIL;
    }

    esp_netif_dns_info_t dns;
    if (addr != IPADDR_ANY && addr != IPADDR_NONE) {
        dns.ip.u_addr.ip4.addr = addr;
    } else {
        // Clear DNS server settings by setting IP address to IPADDR_ANY
        dns.ip.u_addr.ip4.addr = IPADDR_ANY;
    }

    dns.ip.type = IPADDR_TYPE_V4;
    ESP_ERROR_CHECK(esp_netif_set_dns_info(netif, type, &dns));
    return ESP_OK;
}

esp_err_t esp_bridge_netif_set_conflict_check(esp_netif_t *netif, bool enable)
{
    if (netif == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    bridge_netif_t *p = bridge_link;
    while (p) {
        if (p->netif == netif) {
            p->conflict_check = enable;
            return ESP_OK;
        }
        p = p->next;
    }

    return ESP_ERR_NOT_FOUND;
}

esp_err_t esp_bridge_netif_set_ip_info(esp_netif_t *netif, esp_netif_ip_info_t *ip_info, bool save_to_nvs, bool conflict_check)
{
    if (!netif) {
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "[%-12s]", esp_netif_get_ifkey(netif));

    bridge_netif_t *p = bridge_link;

    while (p) {
        if (p->netif == netif) {
            p->conflict_check = conflict_check;
            break;
        }
        p = p->next;
    }

    if (!p) {
        return ESP_FAIL;
    }

    esp_netif_dhcp_status_t state;
    if (ip_info) {
        if (esp_netif_get_flags(netif) & ESP_NETIF_DHCP_SERVER) {
            esp_netif_ip_info_t ip_old;
            memset(&ip_old, 0x0, sizeof(esp_netif_ip_info_t));

            if (!esp_bridge_netif_network_segment_is_valid(ip_info)) {
                ESP_LOGE(TAG, "Invalid IP info: " IPSTR, IP2STR(&ip_info->ip));
                ESP_LOGE(TAG, "Invalid netmask: " IPSTR, IP2STR(&ip_info->netmask));
                return ESP_ERR_INVALID_ARG;
            }
            if (esp_netif_get_ip_info(netif, &ip_old) == ESP_OK) {
                if (ip4_addr_cmp(&ip_old.ip, &ip_info->ip)
                    && ip4_addr_cmp(&ip_old.netmask, &ip_info->netmask)
                    && ip4_addr_cmp(&ip_old.gw, &ip_info->gw)) {
                        if (save_to_nvs) {
                            esp_bridge_save_ip_info_to_nvs(esp_netif_get_ifkey(netif), ip_info, conflict_check);
                        }
                        return ESP_OK;
                    }
            }
            ESP_ERROR_CHECK(esp_netif_dhcps_get_status(netif, &state));

            // Set dhcps ip info
            if (state != ESP_NETIF_DHCP_STOPPED) {
                ESP_ERROR_CHECK(esp_netif_dhcps_stop(netif));
            }
            esp_err_t err = esp_netif_set_ip_info(netif, ip_info);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Failed to set ip info: %x", err);
                esp_netif_set_ip_info(netif, &ip_old);
                err = esp_netif_dhcps_start(netif);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "Failed to start dhcps: %x", err);
                }
                return ESP_FAIL;
            }
            ESP_LOGI(TAG, "Set ip info:" IPSTR, IP2STR(&ip_info->ip));
            ESP_LOGI(TAG, "Set netmask:" IPSTR, IP2STR(&ip_info->netmask));
            ESP_LOGI(TAG, "Set gw:" IPSTR, IP2STR(&ip_info->gw));
            err = esp_netif_dhcps_start(netif);
            if (err != ESP_OK) {
                esp_netif_dhcps_stop(netif);
                esp_netif_set_ip_info(netif, &ip_old);
                esp_netif_dhcps_start(netif);
                ESP_LOGE(TAG, "Failed to start dhcps: %x", err);
                return ESP_FAIL;
            }

            bridge_netif_t *p = bridge_link;
            while (p) {
                if ((netif == p->netif) && DHCPS_NETIF_ID(p->netif)) {
                    esp_ip_addr_t esp_ip_addr_info;
                    esp_ip_addr_info.type = ESP_IPADDR_TYPE_V4;
                    esp_ip_addr_info.u_addr.ip4.addr = ip_info->ip.addr;

                    if (p->dhcps_change_cb) {
                        p->dhcps_change_cb(&esp_ip_addr_info);
                    }
                    break;
                }
                p = p->next;
            }

            esp_bridge_netif_napt_enable(netif);
        } else if (esp_netif_get_flags(netif) & ESP_NETIF_DHCP_CLIENT) {
            ESP_ERROR_CHECK(esp_netif_dhcpc_get_status(netif, &state));

            // Set dhcpc static ip info
            if (state != ESP_NETIF_DHCP_STOPPED) {
                ESP_ERROR_CHECK(esp_netif_dhcpc_stop(netif));
            }
            ESP_ERROR_CHECK(esp_netif_set_ip_info(netif, ip_info));
            ESP_LOGI(TAG, "Set ip info:" IPSTR, IP2STR(&ip_info->ip));
            ESP_ERROR_CHECK(esp_bridge_netif_set_dns_server(netif, ipaddr_addr(CONFIG_BRIDGE_STATIC_DNS_SERVER_MAIN), ESP_NETIF_DNS_MAIN));
            ESP_ERROR_CHECK(esp_bridge_netif_set_dns_server(netif, ipaddr_addr(CONFIG_BRIDGE_STATIC_DNS_SERVER_BACKUP), ESP_NETIF_DNS_BACKUP));
        }
        if (save_to_nvs) {
            esp_bridge_save_ip_info_to_nvs(esp_netif_get_ifkey(netif), ip_info, conflict_check);
        }
    } else {
        if (esp_netif_get_flags(netif) & ESP_NETIF_DHCP_CLIENT) {
            ESP_ERROR_CHECK(esp_netif_dhcpc_get_status(netif, &state));
            if (state != ESP_NETIF_DHCP_STARTED) {
                ESP_ERROR_CHECK(esp_netif_dhcpc_start(netif));
            }
        }
        esp_bridge_erase_ip_info_from_nvs(esp_netif_get_ifkey(netif));
    }

    if (DHCPC_NETIF_ID(netif)) {
        // esp_netif_set_ip_info() and esp_netif_dhcpc_start() clear the global DNS even if the netif is not the default one
        esp_bridge_dns_resync_post();
    }

    return ESP_OK;
}

void esp_bridge_create_all_netif(void)
{
    ESP_LOGI(TAG, "esp-iot-bridge version: %d.%d.%d", IOT_BRIDGE_VER_MAJOR, IOT_BRIDGE_VER_MINOR, IOT_BRIDGE_VER_PATCH);

    ESP_ERROR_CHECK(esp_event_handler_instance_register(BRIDGE_EVENT, BRIDGE_EVENT_ID_DNS_UPDATE, &bridge_dns_update_event_handler, NULL, NULL));

#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SOFTAP)
    esp_bridge_create_softap_netif(NULL, NULL, true, true);
#if defined(CONFIG_BRIDGE_WIFI_PMF_DISABLE)
    esp_wifi_disable_pmf_config(WIFI_IF_AP);
    ESP_LOGI(TAG, "DHCPS Restart, deauth all station");
    esp_wifi_deauth_sta(0);
#endif
#endif

#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_USB)
    esp_bridge_create_usb_netif(NULL, NULL, true, true);
#endif

#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SPI)
    esp_bridge_create_spi_netif(NULL, NULL, true, true);
#endif

#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_SPI)
    uint8_t spi_mac[6] = {0};
    esp_bridge_netif_request_mac(spi_mac);
    esp_bridge_create_spi_netif(NULL, spi_mac, false, false);
#endif

#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SDIO)
    esp_bridge_create_sdio_netif(NULL, NULL, true, true);
#endif

#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_SDIO)
    uint8_t sdio_mac[6] = {0};
    esp_bridge_netif_request_mac(sdio_mac);
    esp_bridge_create_sdio_netif(NULL, sdio_mac, false, false);
#endif

#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_ETHERNET) || defined(CONFIG_BRIDGE_NETIF_ETHERNET_AUTO_WAN_OR_LAN)
    esp_bridge_create_eth_netif(NULL, NULL, true, true);
#endif

#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_ETHERNET) || defined(CONFIG_BRIDGE_NETIF_ETHERNET_AUTO_WAN_OR_LAN)
    esp_bridge_create_eth_netif(NULL, NULL, false, false);
#endif

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(4, 4, 0)
#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_MODEM)
    esp_bridge_create_modem_netif(NULL, NULL, false, false);
#endif
#endif

#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_STATION)
    esp_bridge_create_station_netif(NULL, NULL, false, false);
#if defined(CONFIG_BRIDGE_WIFI_PMF_DISABLE)
    esp_wifi_disable_pmf_config(WIFI_IF_STA);
#endif
#endif
}
