/*
 * SPDX-FileCopyrightText: 2015-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "sdkconfig.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef NIC_LINK_UP
#define NIC_LINK_UP             false
#endif
#ifndef NIC_LINK_DOWN
#define NIC_LINK_DOWN           true
#endif

#if !defined(CONFIG_BRIDGE_DRIVER_LEGACY)
struct esp_dhcps {
    bool set_link;
} __attribute__((packed));

typedef struct esp_dhcps esp_dhcps_t;
#endif

typedef void (*bridge_link_change_cb_t)(bool link_down);

void network_adapter_driver_init(void);

esp_err_t pkt_netif2driver(void *buffer, uint16_t len);

esp_err_t pkt_dhcp_status_change(void *buffer, uint16_t len);

esp_err_t esp_bridge_network_card_reset(void);

void esp_bridge_network_adapter_register_link_cb(bridge_link_change_cb_t cb);

#ifdef __cplusplus
}
#endif
