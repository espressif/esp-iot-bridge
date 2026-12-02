/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "sdkconfig.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "eh_host_port_master_config.h"
#include "eh_common_header.h"
#include "eh_common_interface.h"
#include "eh_common_fw_version.h"
#include "eh_host_event.h"
#include "eh_host_transport_config.h"
#include "eh_host_mcu_transport.h"
#include "eh_host_mcu_transport_channels.h"
#include "eh_host_mcu_transport_state.h"
#include "eh_host_bus.h"
#include "eh_host_port_power.h"
#include "eh_host_raw_tp_stats.h"
#include "network_adapter.h"

ESP_EVENT_DEFINE_BASE(EH_HOST_EVENT);

extern esp_netif_t *network_adapter_netif;

static const char *TAG = "NETWORK_ADAPTER_HOST";
static bool s_init_done = false;
static bridge_link_change_cb_t s_link_cb = NULL;
static eh_host_channel_tx_fn_t s_sta_tx_fn = NULL;
static eh_host_channel_t *s_sta_chan = NULL;

/* Raw-TP stubs (raw-TP test engine is not compiled in iot_bridge) */
void eh_host_raw_tp_update_rx_len(const uint8_t *payload, uint16_t payload_len)
{
    (void)payload;
    (void)payload_len;
}

void eh_host_raw_tp_deinit(void)
{
}

void bridge_host_handle_dhcps_changed(const uint8_t *payload, uint16_t len)
{
    if (!payload || len < sizeof(esp_dhcps_t)) {
        return;
    }

    const esp_dhcps_t *dhcps = (const esp_dhcps_t *)payload;
    ESP_LOGW(TAG, "Slave DHCPS link status changed: %s",
             dhcps->set_link == NIC_LINK_DOWN ? "DOWN" : "UP");
    if (s_link_cb) {
        s_link_cb(dhcps->set_link);
    }
}

void esp_bridge_network_adapter_register_link_cb(bridge_link_change_cb_t cb)
{
    s_link_cb = cb;
}

static esp_err_t host_sta_rx_cb(void *h, void *buf, void *buff_to_free, size_t len)
{
    (void)h;
    if (!buf || !len || !network_adapter_netif) {
        free(buff_to_free);
        return ESP_OK;
    }

#ifdef CONFIG_LWIP_L2_TO_L3_COPY
    esp_netif_receive(network_adapter_netif, buf, len, NULL);
    free(buff_to_free);
#else
    if (esp_netif_receive(network_adapter_netif, buf, len, buff_to_free) != ESP_OK) {
        free(buff_to_free);
    }
#endif
    return ESP_OK;
}

esp_err_t pkt_netif2driver(void *buffer, uint16_t len)
{
    if (!s_init_done || !buffer || !len) {
        return ESP_OK;
    }

    if (!eh_host_mcu_transport_state_is_tx_ready()) {
        return ESP_OK;
    }

    if (s_sta_tx_fn) {
        return s_sta_tx_fn(s_sta_chan, buffer, len);
    }
    return eh_host_transport_tx(ESP_STA_IF, 0, (const uint8_t *)buffer, len, 0);
}

esp_err_t pkt_dhcp_status_change(void *buffer, uint16_t len)
{
    if (!s_init_done || !buffer || !len || !eh_host_mcu_transport_state_is_tx_ready()) {
        return ESP_OK;
    }

    return eh_host_transport_tx(ESP_STA_IF, 0, (const uint8_t *)buffer, len, BRIDGE_FLAG_DHCPS_CHANGED);
}

esp_err_t esp_bridge_network_card_reset(void)
{
    esp_dhcps_t esp_dhcps = {0};
    esp_dhcps.set_link = NIC_LINK_DOWN;
    pkt_dhcp_status_change(&esp_dhcps, sizeof(esp_dhcps_t));
    ESP_LOGW(TAG, "Down Nic");

    esp_dhcps.set_link = NIC_LINK_UP;
    pkt_dhcp_status_change(&esp_dhcps, sizeof(esp_dhcps_t));
    ESP_LOGW(TAG, "Up Nic");

    return ESP_OK;
}

static void host_bringup_task(void *arg)
{
    (void)arg;
    const uint32_t wait_timeout_ms = 10000;
    const uint32_t poll_ms = 200;

    for (uint32_t attempt = 1; ; attempt++) {
        ESP_LOGI(TAG, "Connecting to bridge slave (attempt %" PRIu32 ")...", attempt);
        if (eh_host_bus_connect_to_slave() == 0) {
            uint32_t elapsed = 0;
            while (!eh_host_mcu_transport_state_is_tx_ready() && elapsed < wait_timeout_ms) {
                vTaskDelay(pdMS_TO_TICKS(poll_ms));
                elapsed += poll_ms;
            }
            if (eh_host_mcu_transport_state_is_tx_ready()) {
                ESP_LOGI(TAG, "Bridge slave transport is UP (TX_ACTIVE)");
                if (s_link_cb) {
                    s_link_cb(NIC_LINK_UP);
                }
                break;
            }
        }
        ESP_LOGW(TAG, "Slave bringup attempt %" PRIu32 " timed out, retrying...", attempt);
        eh_host_port_reset_slave();
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    vTaskDelete(NULL);
}

void network_adapter_driver_init(void)
{
    if (s_init_done) {
        return;
    }

    ESP_LOGI(TAG, "*********************************************************************");
    ESP_LOGI(TAG, "    ESP-IoT-Bridge Host Transport :: esp-hosted-mcu %s-%d.%d.%d",
             PROJECT_NAME, PROJECT_VERSION_MAJOR_1, PROJECT_VERSION_MINOR_1, PROJECT_VERSION_PATCH_1);
#if EH_HOST_TRANSPORT_BUS_SPI
    ESP_LOGI(TAG, "    Transport used :: SPI Host");
#elif EH_HOST_TRANSPORT_BUS_SDIO
    ESP_LOGI(TAG, "    Transport used :: SDIO Host");
#endif
    ESP_LOGI(TAG, "*********************************************************************");

    if (!eh_host_transport_is_config_valid()) {
        if (eh_host_transport_set_default_config() != EH_HOST_TRANSPORT_RC_OK) {
            ESP_LOGE(TAG, "Failed to set default host transport config");
            return;
        }
    }
    eh_host_transport_config_set_in_use(true);

    s_sta_chan = eh_host_transport_add_channel(NULL, ESP_STA_IF, 0, &s_sta_tx_fn, host_sta_rx_cb);
    if (!s_sta_chan) {
        ESP_LOGE(TAG, "Failed to register ESP_STA_IF host channel");
        return;
    }

    if (eh_host_mcu_transport_init() != 0) {
        ESP_LOGE(TAG, "Failed to initialize host MCU transport");
        return;
    }

    s_init_done = true;

    BaseType_t rc = xTaskCreate(host_bringup_task, "bridge_host_up",
                                EH_HOST_DEFLT_TASK_STACK_BYTES, NULL,
                                EH_HOST_DEFLT_TASK_PRIORITY - 2, NULL);
    assert(rc == pdTRUE);
}
