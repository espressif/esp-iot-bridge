/*
 * SPDX-FileCopyrightText: 2015-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include <unistd.h>
#include <endian.h>

#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "driver/gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#include "eh_cp_master_config.h"
#include "eh_header.h"
#include "eh_interface.h"
#include "eh_caps.h"
#include "eh_tlv.h"
#include "eh_tlv_tags.h"
#include "eh_frame.h"
#include "eh_transport_cp.h"
#include "eh_common_fw_version.h"
#include "network_adapter.h"

#ifdef CONFIG_BRIDGE_BT_ENABLED
#include "esp_mac.h"
#include "slave_bt.h"
#endif

extern esp_netif_t *network_adapter_netif;

static const char TAG[] = "NETWORK_ADAPTER";
static bool init_done = false;

volatile uint8_t datapath = 0;
static volatile uint8_t datapath_open_pending = 0;

interface_context_t *if_context = NULL;
interface_handle_t *if_handle = NULL;
slave_config_t slv_cfg_g;
slave_state_t slv_state_g;

static SemaphoreHandle_t host_reset_sem = NULL;
static TaskHandle_t s_recv_task_handle = NULL;

#if EH_CP_TRANSPORT_SPI
#define ESP_GPIO_SLAVE_RESET EH_CP_SPI_PIN_RESET
#elif EH_CP_TRANSPORT_SDIO
#define ESP_GPIO_SLAVE_RESET EH_CP_SDIO_PIN_RESET
#else
#define ESP_GPIO_SLAVE_RESET -1
#endif

static void print_firmware_version(void)
{
    ESP_LOGI(TAG, "*********************************************************************");
    ESP_LOGI(TAG, "    ESP-IoT-Bridge Slave Transport :: esp-hosted-mcu %s-%d.%d.%d",
             PROJECT_NAME, PROJECT_VERSION_MAJOR_1, PROJECT_VERSION_MINOR_1, PROJECT_VERSION_PATCH_1);
#if EH_CP_TRANSPORT_SPI
    const char *tp = "SPI";
#elif EH_CP_TRANSPORT_SDIO
    const char *tp = "SDIO";
#else
    const char *tp = "UNKNOWN";
#endif
    ESP_LOGI(TAG, "    Transport used :: %s", tp);
    ESP_LOGI(TAG, "*********************************************************************");
}

static uint8_t get_capabilities(void)
{
    uint8_t cap = 0;

    ESP_LOGI(TAG, "Supported features are:");
#if EH_CP_TRANSPORT_SPI
    ESP_LOGI(TAG, "- WLAN over SPI");
    cap |= ESP_WLAN_SPI_SUPPORT;
#elif EH_CP_TRANSPORT_SDIO
    ESP_LOGI(TAG, "- WLAN over SDIO");
    cap |= ESP_WLAN_SDIO_SUPPORT;
#endif

#if EH_CP_CHECKSUM
    cap |= ESP_CHECKSUM_ENABLED;
#endif

#ifdef CONFIG_BRIDGE_BT_ENABLED
    cap |= get_bluetooth_capabilities();
#endif
    ESP_LOGI(TAG, "capabilities: 0x%02x", cap);
    return cap;
}

static void process_tx_pkt(interface_buffer_handle_t *buf_handle)
{
    if (!datapath) {
        if (buf_handle->free_buf_handle && buf_handle->priv_buffer_handle) {
            buf_handle->free_buf_handle(buf_handle->priv_buffer_handle);
            buf_handle->priv_buffer_handle = NULL;
        }
        ESP_LOGD(TAG, "Data path not open yet, drop TX packet");
        return;
    }

    if (if_context && if_context->if_ops && if_context->if_ops->write) {
        if_context->if_ops->write(if_handle, buf_handle);
    }

    /* Transport takes ownership (e.g. SDIO) by clearing priv_buffer_handle;
     * synchronous copy transports (SPI) leave it for us to free. */
    if (buf_handle->free_buf_handle && buf_handle->priv_buffer_handle) {
        buf_handle->free_buf_handle(buf_handle->priv_buffer_handle);
        buf_handle->priv_buffer_handle = NULL;
    }
}

int send_to_host_queue(interface_buffer_handle_t *buf_handle, uint8_t queue_type)
{
    (void)queue_type;
    process_tx_pkt(buf_handle);
    return ESP_OK;
}

static esp_err_t compose_sta_if_pkt(interface_buffer_handle_t *buf_handle, void *buffer, uint16_t len, uint8_t flags)
{
    uint8_t *netif_buf = (uint8_t *)malloc(len);
    if (!netif_buf) {
        ESP_LOGE(TAG, "Netif send packet: memory allocation failed");
        return ESP_ERR_NO_MEM;
    }

    memcpy(netif_buf, buffer, len);

    memset(buf_handle, 0, sizeof(*buf_handle));
    buf_handle->if_type = ESP_STA_IF;
    buf_handle->if_num = 0;
    buf_handle->payload_len = len;
    buf_handle->payload = netif_buf;
    buf_handle->flags = flags;
    buf_handle->priv_buffer_handle = netif_buf;
    buf_handle->free_buf_handle = free;

    return ESP_OK;
}

esp_err_t pkt_netif2driver(void *buffer, uint16_t len)
{
    if (!init_done || !buffer || !len || !datapath) {
        return ESP_OK;
    }

    interface_buffer_handle_t buf_handle;
    esp_err_t ret = compose_sta_if_pkt(&buf_handle, buffer, len, 0);
    if (ret != ESP_OK) {
        return ret;
    }

    return send_to_host_queue(&buf_handle, PRIO_Q_OTHERS);
}

esp_err_t pkt_dhcp_status_change(void *buffer, uint16_t len)
{
    if (!init_done || !buffer || !len || !datapath) {
        return ESP_OK;
    }

    interface_buffer_handle_t buf_handle;
    esp_err_t ret = compose_sta_if_pkt(&buf_handle, buffer, len, BRIDGE_FLAG_DHCPS_CHANGED);
    if (ret != ESP_OK) {
        return ret;
    }

    return send_to_host_queue(&buf_handle, PRIO_Q_OTHERS);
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

void esp_bridge_network_adapter_register_link_cb(bridge_link_change_cb_t cb)
{
    (void)cb;
}

static void host_to_slave_reconfig(uint8_t *evt_buf, uint16_t len)
{
    uint16_t len_left = len;
    uint8_t *pos = evt_buf;

    if (!evt_buf) {
        return;
    }

    while (len_left >= 2) {
        uint8_t tag = pos[0];
        uint8_t tag_len = pos[1];

        if ((uint16_t)tag_len + 2u > len_left) {
            ESP_LOGW(TAG, "TLV truncated: tag=0x%02x len=%u remaining=%u", tag, tag_len, len_left);
            break;
        }

        if (tag == HOST_CAPABILITIES && tag_len >= 1) {
            ESP_LOGI(TAG, "Host capabilities: 0x%02x", pos[2]);
        } else if (tag == RCVD_ESP_FIRMWARE_CHIP_ID && tag_len >= 1) {
            if (CONFIG_IDF_FIRMWARE_CHIP_ID != pos[2]) {
                ESP_LOGW(TAG, "Chip id returned[%u] != local chip id[%u]",
                         pos[2], CONFIG_IDF_FIRMWARE_CHIP_ID);
            }
        } else if (tag == SLV_CONFIG_THROTTLE_HIGH_THRESHOLD && tag_len >= 1) {
            slv_cfg_g.throttle_high_threshold = pos[2];
        } else if (tag == SLV_CONFIG_THROTTLE_LOW_THRESHOLD && tag_len >= 1) {
            slv_cfg_g.throttle_low_threshold = pos[2];
        } else if (tag == SLV_CONFIG_SET_TRANSFER_SIZE && tag_len >= 4) {
            if (if_context && if_context->if_ops && if_context->if_ops->set_transfer_size) {
                uint32_t transfer_size = eh_tlv_val_u32_le(pos + 2, tag_len);
                if (if_context->if_ops->set_transfer_size(transfer_size) == ESP_OK) {
                    ESP_LOGI(TAG, "Transfer size set to %" PRIu32, transfer_size);
                }
            }
        } else if (tag == EH_PRIV_RPC_VERSION && tag_len >= 1) {
            ESP_LOGI(TAG, "Host handshake RPC version: V%u (bridge L2 mode)", pos[2]);
        } else {
            ESP_LOGD(TAG, "Ignored H->S TLV tag=0x%02x len=%u", tag, tag_len);
        }

        pos += (tag_len + 2);
        len_left -= (tag_len + 2);
    }
}

static void process_priv_pkt(uint8_t *payload, uint16_t payload_len)
{
    if (!payload || payload_len < sizeof(struct esp_priv_event)) {
        return;
    }

    struct esp_priv_event *event = (struct esp_priv_event *)payload;
    uint16_t avail = payload_len - sizeof(struct esp_priv_event);
    uint16_t evt_len = event->event_len <= avail ? event->event_len : avail;

    if (eh_is_priv_event_init(event->event_type)) {
        ESP_LOGI(TAG, "Host init_config received (len=%u)", evt_len);
        host_to_slave_reconfig(event->event_data, evt_len);
    } else {
        ESP_LOGD(TAG, "Drop unknown priv event 0x%02x", event->event_type);
    }
}

static void process_rx_pkt(interface_buffer_handle_t *buf_handle)
{
    uint8_t *payload = buf_handle->payload;
    uint16_t payload_len = buf_handle->payload_len;

    if (!payload || !payload_len) {
        goto done;
    }

#if CONFIG_ESP_WLAN_DEBUG
    ESP_LOG_BUFFER_HEXDUMP("H -> S", payload, payload_len > 32 ? 32 : payload_len, ESP_LOG_INFO);
#endif

    if (buf_handle->if_type == ESP_PRIV_IF) {
        process_priv_pkt(payload, payload_len);
    } else if (buf_handle->if_type == ESP_STA_IF && network_adapter_netif) {
#ifdef CONFIG_LWIP_L2_TO_L3_COPY
        esp_netif_receive(network_adapter_netif, payload, payload_len, NULL);
#else
        uint8_t *copy = (uint8_t *)malloc(payload_len);
        if (copy) {
            memcpy(copy, payload, payload_len);
            if (esp_netif_receive(network_adapter_netif, copy, payload_len, copy) != ESP_OK) {
                free(copy);
            }
        }
#endif
    }
#if defined(CONFIG_BRIDGE_BT_ENABLED) && BLUETOOTH_HCI
    else if (buf_handle->if_type == ESP_HCI_IF) {
        process_hci_rx_pkt(payload, payload_len);
    }
#endif
    else {
        ESP_LOGD(TAG, "Drop RX frame if_type=%u len=%u", buf_handle->if_type, payload_len);
    }

done:
    if (buf_handle->free_buf_handle && buf_handle->priv_buffer_handle) {
        buf_handle->free_buf_handle(buf_handle->priv_buffer_handle);
        buf_handle->priv_buffer_handle = NULL;
    }
}

static inline bool recv_ready(void)
{
    return datapath && if_handle && if_handle->state == ACTIVE;
}

IRAM_ATTR void eh_cp_recv_kick(void)
{
    if (!s_recv_task_handle) {
        return;
    }
    if (xPortInIsrContext()) {
        BaseType_t yield = pdFALSE;
        vTaskNotifyGiveFromISR(s_recv_task_handle, &yield);
        if (yield) {
            portYIELD_FROM_ISR();
        }
    } else {
        xTaskNotifyGive(s_recv_task_handle);
    }
}

static void recv_task(void *pvParameters)
{
    (void)pvParameters;
    interface_buffer_handle_t buf_handle = {0};

    for (;;) {
        while (!recv_ready()) {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
        }

        if (if_context && if_context->if_ops && if_context->if_ops->read) {
            int len = if_context->if_ops->read(if_handle, &buf_handle);
            if (len <= 0) {
                continue;
            }
            process_rx_pkt(&buf_handle);
        }
    }
}

static void host_reset_task(void *pvParameters)
{
    (void)pvParameters;
    uint32_t feat_caps[EH_FEAT_CAPS_COUNT] = {0};
    uint8_t capa = get_capabilities();
    uint32_t ext_capa = ESP_EXT_CAP_NW_SPLIT_REPORTED;

    for (;;) {
        if (host_reset_sem && xSemaphoreTake(host_reset_sem, portMAX_DELAY) == pdTRUE) {
            ESP_LOGI(TAG, "Send slave up event to host");
            generate_startup_event(capa, ext_capa, 0, feat_caps);
        }
    }
}

static int event_handler(uint8_t val)
{
    switch (val) {
    case ESP_OPEN_DATA_PATH:
        ESP_EARLY_LOGI(TAG, "event_handler: ESP_OPEN_DATA_PATH");
        if (if_handle) {
            if_handle->state = ACTIVE;
            datapath = 1;
            eh_cp_recv_kick();
            if (host_reset_sem) {
                xSemaphoreGive(host_reset_sem);
            }
        } else {
            datapath_open_pending = 1;
        }
        break;

    case ESP_CLOSE_DATA_PATH:
        datapath = 0;
        datapath_open_pending = 0;
        eh_cp_recv_kick();
        if (if_handle && if_handle->state > DEACTIVE) {
            if_handle->state = DEACTIVE;
        }
        ESP_EARLY_LOGI(TAG, "event_handler: ESP_CLOSE_DATA_PATH");
        break;

    case ESP_POWER_SAVE_OFF:
        datapath = 1;
        if (if_handle) {
            if_handle->state = ACTIVE;
        }
        eh_cp_recv_kick();
        break;

    default:
        ESP_EARLY_LOGD(TAG, "event_handler: event %u", (unsigned int)val);
        break;
    }
    return 0;
}

#if defined(ESP_GPIO_SLAVE_RESET) && (ESP_GPIO_SLAVE_RESET != -1)
#define SLAVE_RESET_MIN_PULSE_US 2000

static void IRAM_ATTR gpio_resetpin_isr_handler(void *arg)
{
    (void)arg;
    static uint32_t fall_us;
    uint32_t now_us = (uint32_t)esp_timer_get_time();

    if (gpio_get_level(ESP_GPIO_SLAVE_RESET) == 0) {
        fall_us = now_us;
        return;
    }
    if (now_us - fall_us >= SLAVE_RESET_MIN_PULSE_US) {
        esp_restart();
    }
}

static void register_reset_pin(int gpio_num)
{
    ESP_LOGI(TAG, "Using GPIO [%d] as slave soft-reset pin", gpio_num);
    gpio_reset_pin(gpio_num);

    gpio_config_t conf = {
        .intr_type    = GPIO_INTR_ANYEDGE,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = 1,
        .pin_bit_mask = (1ULL << gpio_num),
    };
    gpio_config(&conf);

    esp_err_t rc = gpio_install_isr_service(0);
    if (rc != ESP_OK && rc != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "gpio_install_isr_service failed: %s", esp_err_to_name(rc));
        return;
    }
    gpio_isr_handler_add(gpio_num, gpio_resetpin_isr_handler, NULL);
}
#endif

void network_adapter_driver_init(void)
{
    if (init_done) {
        return;
    }

    print_firmware_version();

    host_reset_sem = xSemaphoreCreateBinary();
    assert(host_reset_sem);

#ifdef CONFIG_BRIDGE_BT_ENABLED
    uint8_t mac[MAC_SIZE_BYTES] = {0};
    initialise_bluetooth();
    if (esp_read_mac(mac, ESP_MAC_BT) == ESP_OK) {
        ESP_LOGI(TAG, "ESP Bluetooth MAC addr: %02x:%02x:%02x:%02x:%02x:%02x",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
#endif

#if defined(ESP_GPIO_SLAVE_RESET) && (ESP_GPIO_SLAVE_RESET != -1)
    register_reset_pin(ESP_GPIO_SLAVE_RESET);
#endif

    if_context = interface_insert_driver(event_handler);
    if (!if_context || !if_context->if_ops) {
        ESP_LOGE(TAG, "Failed to insert slave transport driver");
        return;
    }

#if EH_CP_TRANSPORT_SPI
    datapath = 1;
    xSemaphoreGive(host_reset_sem);
#endif

    if_handle = if_context->if_ops->init();
    if (!if_handle) {
        ESP_LOGE(TAG, "Failed to initialize slave transport driver");
        return;
    }

    assert(xTaskCreate(recv_task, "recv_task",
                       EH_CP_TASK_STACK_SIZE, NULL,
                       EH_CP_TASK_PRIO_DEFAULT, &s_recv_task_handle) == pdTRUE);

    if (datapath_open_pending) {
        datapath_open_pending = 0;
        if_handle->state = ACTIVE;
        datapath = 1;
        eh_cp_recv_kick();
        xSemaphoreGive(host_reset_sem);
    }

    assert(xTaskCreate(host_reset_task, "host_reset_task",
                       EH_CP_TASK_STACK_SIZE, NULL,
                       EH_CP_TASK_PRIO_DEFAULT, NULL) == pdTRUE);

    init_done = true;
    ESP_LOGI(TAG, "Slave transport driver initialized");
}
