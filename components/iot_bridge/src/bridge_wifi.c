/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "freertos/event_groups.h"

#include "lwip/opt.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "lwip/ip_addr.h"
#include "dhcpserver/dhcpserver.h"

#include "esp_bridge_config.h"
#include "esp_bridge_wifi.h"
#include "esp_bridge_internal.h"

#include "esp_bridge.h"

#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_STATION) || defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SOFTAP)

#define BRIDGE_EVENT_STA_CONNECTED  BIT0

static const char *TAG = "bridge_wifi";
static EventGroupHandle_t s_wifi_event_group = NULL;

static esp_netif_t *softap_netif = NULL;
static esp_netif_t *station_netif = NULL;

esp_err_t esp_bridge_wifi_set_config(wifi_interface_t interface, wifi_config_t *conf)
{
    esp_err_t ret = ESP_FAIL;
    switch (interface) {
    case WIFI_IF_STA:
        ESP_LOGI(TAG, "[%s] sta ssid: %.32s password: %.64s", __func__, conf->sta.ssid, conf->sta.password);
        ret = esp_wifi_set_config(WIFI_IF_STA, conf);
#if defined(CONFIG_BRIDGE_WIFI_PMF_DISABLE)
        esp_wifi_disable_pmf_config(WIFI_IF_STA);
#endif
        break;

    case WIFI_IF_AP: {
#if CONFIG_BRIDGE_SOFTAP_SSID_END_WITH_THE_MAC
        uint8_t softap_mac[BRIDGE_MAC_MAX_LEN];
        char suffix[8];
        esp_wifi_get_mac(WIFI_IF_AP, softap_mac);
        char temp_ssid[sizeof(conf->ap.ssid) + 1];
        memcpy(temp_ssid, (char*)conf->ap.ssid, sizeof(temp_ssid));
        snprintf(suffix, sizeof(suffix), "_%02x%02x%02x", softap_mac[3], softap_mac[4], softap_mac[5]);
        if (strlen(temp_ssid) + strlen(suffix) > 32) {
            return ESP_FAIL;
        }
        strcat(temp_ssid, suffix);
        memcpy((char*)conf->ap.ssid, temp_ssid, sizeof(conf->ap.ssid));
#endif
        conf->ap.max_connection = BRIDGE_SOFTAP_MAX_CONNECT_NUMBER;
        conf->ap.authmode = strnlen((char*)conf->ap.password, sizeof(conf->ap.password)) < 8 ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
        ESP_LOGI(TAG, "[%s] softap ssid: %.32s password: %.64s", __func__, conf->ap.ssid, conf->ap.password);
        ret = esp_wifi_set_config(WIFI_IF_AP, conf);
#if defined(CONFIG_BRIDGE_WIFI_PMF_DISABLE)
        esp_wifi_disable_pmf_config(WIFI_IF_AP);
#endif
        ESP_LOGI(TAG, "SoftAP config changed, deauth all station");
        esp_wifi_deauth_sta(0);
        break;
    }

    default:
        break;
    }
    return ret;
}

esp_err_t esp_bridge_wifi_set(wifi_mode_t mode,
                              const char *ssid,
                              const char *password,
                              const char *bssid)
{
    ESP_PARAM_CHECK(ssid);
    ESP_PARAM_CHECK(password);

    wifi_config_t wifi_cfg;
    memset(&wifi_cfg, 0x0, sizeof(wifi_config_t));

    if (mode & WIFI_MODE_STA) {
        memcpy((char *)wifi_cfg.sta.ssid, ssid, sizeof(wifi_cfg.sta.ssid));
        strlcpy((char *)wifi_cfg.sta.password, password, sizeof(wifi_cfg.sta.password));

        if (bssid != NULL) {
            wifi_cfg.sta.bssid_set = 1;
            memcpy((char *)wifi_cfg.sta.bssid, bssid, sizeof(wifi_cfg.sta.bssid));
            ESP_LOGI(TAG, "[%s] sta ssid: %.32s password: %.64s MAC "MACSTR"", __func__, ssid, password, MAC2STR(wifi_cfg.sta.bssid));
        } else {
            ESP_LOGI(TAG, "[%s] sta ssid: %.32s password: %.64s", __func__, ssid, password);
        }

        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg));
#if defined(CONFIG_BRIDGE_WIFI_PMF_DISABLE)
        esp_wifi_disable_pmf_config(WIFI_IF_STA);
#endif
    }

    if (mode & WIFI_MODE_AP) {
        char softap_ssid[BRIDGE_SSID_MAX_LEN + 1];
        memcpy(softap_ssid, ssid, sizeof(softap_ssid));
#if CONFIG_BRIDGE_SOFTAP_SSID_END_WITH_THE_MAC
        uint8_t softap_mac[BRIDGE_MAC_MAX_LEN];
        char suffix[8];
        esp_wifi_get_mac(WIFI_IF_AP, softap_mac);
        snprintf(suffix, sizeof(suffix), "_%02x%02x%02x", softap_mac[3], softap_mac[4], softap_mac[5]);
        strcat(softap_ssid, suffix);
#endif
        memcpy((char*)wifi_cfg.ap.ssid, softap_ssid, sizeof(wifi_cfg.ap.ssid));
        strlcpy((char*)wifi_cfg.ap.password, password, sizeof(wifi_cfg.ap.password));
        wifi_cfg.ap.max_connection = BRIDGE_SOFTAP_MAX_CONNECT_NUMBER;
        wifi_cfg.ap.authmode = strnlen((char*)wifi_cfg.ap.password, sizeof(wifi_cfg.ap.password)) < 8 ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_cfg));
#if defined(CONFIG_BRIDGE_WIFI_PMF_DISABLE)
        esp_wifi_disable_pmf_config(WIFI_IF_AP);
#endif
        ESP_LOGI(TAG, "[%s] softap ssid: %.32s password: %.64s", __func__, (char*)wifi_cfg.ap.ssid, (char*)wifi_cfg.ap.password);
        ESP_LOGI(TAG, "SoftAP config changed, deauth all station");
        esp_wifi_deauth_sta(0);
    }

    return ESP_OK;
}

static esp_err_t esp_bridge_wifi_init(void)
{
    if (s_wifi_event_group) {
        return ESP_OK;
    }

    s_wifi_event_group = xEventGroupCreate();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_NULL));

    esp_wifi_start();

    return ESP_OK;
}
#endif /* CONFIG_BRIDGE_EXTERNAL_NETIF_STATION || CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SOFTAP */

#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_STATION)

static void ip_event_sta_got_ip_handler(void *arg, esp_event_base_t event_base,
    int32_t event_id, void *event_data)
{
    ip_event_got_ip_t *event = (ip_event_got_ip_t*)event_data;
    ESP_LOGI(TAG, "Station connected with IP Address:" IPSTR, IP2STR(&event->ip_info.ip));

    esp_bridge_dns_sync(event->esp_netif);

    esp_bridge_netif_network_segment_conflict_update(event->esp_netif);
    xEventGroupSetBits(s_wifi_event_group, BRIDGE_EVENT_STA_CONNECTED);
}

static void wifi_event_sta_connected_handler(void *arg, esp_event_base_t event_base,
    int32_t event_id, void *event_data)
{
    esp_bridge_dns_resync_post();
}

/* Event handler for catching system events */
static void wifi_event_sta_disconnected_handler(void *arg, esp_event_base_t event_base,
    int32_t event_id, void *event_data)
{
    esp_bridge_dns_resync_post();
#if !CONFIG_BRIDGE_STATION_CANCEL_AUTO_CONNECT_WHEN_DISCONNECTED
    ESP_LOGE(TAG, "Disconnected. Connecting to the AP again...");
    esp_wifi_connect();
#endif
    xEventGroupClearBits(s_wifi_event_group, BRIDGE_EVENT_STA_CONNECTED);
}

esp_netif_t *esp_bridge_get_station_netif(void)
{
    return station_netif;
}

esp_netif_t* esp_bridge_create_station_netif(esp_netif_ip_info_t* ip_info, uint8_t mac[6], bool data_forwarding, bool enable_dhcps)
{
    wifi_mode_t mode = WIFI_MODE_NULL;

    if (data_forwarding || enable_dhcps) {
        return NULL;
    }

    esp_bridge_wifi_init();
    esp_netif_inherent_config_t sta_inherent_config = ESP_NETIF_INHERENT_DEFAULT_WIFI_STA();
    sta_inherent_config.route_prio = CONFIG_BRIDGE_STATION_ROUTE_PRIO;
    station_netif = esp_netif_create_wifi(WIFI_IF_STA, &sta_inherent_config);
    assert(station_netif);
    ESP_ERROR_CHECK(esp_wifi_set_default_wifi_sta_handlers());
    esp_bridge_netif_list_add(station_netif, NULL, NULL);

    esp_wifi_get_mode(&mode);
    if (mode != WIFI_MODE_STA && mode != WIFI_MODE_APSTA) {
        mode |= WIFI_MODE_STA;
        ESP_ERROR_CHECK(esp_wifi_set_mode(mode));
    }

    wifi_sta_config_t router_config;
    /* Get WiFi Station configuration */
    esp_wifi_get_config(WIFI_IF_STA, (wifi_config_t*)&router_config);

    /* Get Wi-Fi Station ssid success */
    if (strlen((const char*)router_config.ssid)) {
        ESP_LOGI(TAG, "Found ssid %.32s", (const char*)router_config.ssid);
        ESP_LOGI(TAG, "Found password %.64s", (const char*)router_config.password);
    }

    if (ip_info) {
        if (esp_bridge_netif_set_ip_info(station_netif, ip_info, true, true) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to set IP info");
        }
    } else {
        esp_netif_ip_info_t ip_info_from_nvs;
        bool conflict_check = true;
        if (esp_bridge_load_ip_info_from_nvs(esp_netif_get_ifkey(station_netif), &ip_info_from_nvs, &conflict_check) == ESP_OK) {
            if (esp_bridge_netif_set_ip_info(station_netif, &ip_info_from_nvs, true, conflict_check) != ESP_OK) {
                ESP_LOGE(TAG, "Failed to set IP info from NVS");
                return NULL;
            }
        }
    }

    /* Register our event handler for Wi-Fi, IP and Provisioning related events */
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, &wifi_event_sta_connected_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &wifi_event_sta_disconnected_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &ip_event_sta_got_ip_handler, NULL, NULL));

    return station_netif;
}
#endif /* CONFIG_BRIDGE_EXTERNAL_NETIF_STATION */

#if defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SOFTAP)
static bool esp_bridge_softap_dhcps = false;

static void wifi_event_ap_start_handler(void *arg, esp_event_base_t event_base,
    int32_t event_id, void *event_data)
{
    esp_netif_t *softap_netif = esp_bridge_get_softap_netif();
    if (softap_netif) {
        if (esp_bridge_softap_dhcps) {
            esp_netif_t *external_netif = esp_netif_get_default_netif();
            if (external_netif && (esp_netif_get_flags(external_netif) & ESP_NETIF_DHCP_SERVER)) {
                external_netif = NULL;
            }
            esp_bridge_update_dns_info(external_netif, softap_netif);
        }
        esp_bridge_netif_napt_enable(softap_netif);
    }
}

static void wifi_event_ap_staconnected_handler(void* arg, esp_event_base_t event_base,
    int32_t event_id, void* event_data)
{
    ESP_LOGI(TAG, "STA Connecting to the AP again...");
}

static void wifi_event_ap_stadisconnected_handler(void* arg, esp_event_base_t event_base,
    int32_t event_id, void* event_data)
{
    ESP_LOGE(TAG, "STA Disconnect to the AP");
}

static esp_err_t softap_netif_dhcp_status_change_cb(esp_ip_addr_t* ip_info)
{
    esp_err_t ret = ESP_FAIL;
    ESP_LOGI(TAG, "SoftAP IP network segment has changed, deauth all station");
    if (esp_wifi_deauth_sta(0) == ESP_OK) {
        ret = ESP_OK;
    }

    return ret;
}

esp_netif_t *esp_bridge_get_softap_netif(void)
{
    return softap_netif;
}

esp_netif_t* esp_bridge_create_softap_netif(esp_netif_ip_info_t *ip_info, uint8_t mac[6], bool data_forwarding, bool enable_dhcps)
{
    esp_netif_ip_info_t allocate_ip_info;
    wifi_mode_t mode = WIFI_MODE_NULL;
    bool conflict_check = true;

    if (!data_forwarding) {
        return NULL;
    }

    esp_bridge_wifi_init();

    softap_netif = esp_netif_create_default_wifi_ap();

    if (enable_dhcps) {
        dhcps_offer_t dhcps_dns_value = OFFER_DNS;
        ESP_ERROR_CHECK(esp_netif_dhcps_option(softap_netif, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &dhcps_dns_value, sizeof(dhcps_dns_value)));
    }

    esp_wifi_get_mode(&mode);
    if (mode != WIFI_MODE_AP && mode != WIFI_MODE_APSTA) {
        mode |= WIFI_MODE_AP;
        ESP_ERROR_CHECK(esp_wifi_set_mode(mode));
    }

    esp_bridge_netif_list_add(softap_netif, softap_netif_dhcp_status_change_cb, softap_netif_dhcp_status_change_cb);

    if (!ip_info) {
        if (esp_bridge_load_ip_info_from_nvs(esp_netif_get_ifkey(softap_netif), &allocate_ip_info, &conflict_check) != ESP_OK) {
            if (enable_dhcps) {
                if (esp_bridge_netif_request_ip(softap_netif, &allocate_ip_info) == ESP_OK) {
                    ip_info = &allocate_ip_info;
                } else {
                    ESP_LOGE(TAG, "No available LAN subnet for SoftAP");
                }
            }
        } else {
            ip_info = &allocate_ip_info;
        }
    }

    if (ip_info) {
        if (esp_bridge_netif_set_ip_info(softap_netif, ip_info, true, conflict_check) != ESP_OK) {
            if (esp_bridge_netif_request_ip(softap_netif, &allocate_ip_info) == ESP_OK) {
                if (esp_bridge_netif_set_ip_info(softap_netif, &allocate_ip_info, true, conflict_check) != ESP_OK) {
                    ESP_LOGE(TAG, "Failed to set IP info");
                }
            } else {
                ESP_LOGE(TAG, "No available LAN subnet for SoftAP");
            }
        }
    }

    esp_bridge_softap_dhcps = enable_dhcps;

    /* Register our event handler for Wi-Fi, IP and Provisioning related events */
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_AP_START, &wifi_event_ap_start_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_AP_STACONNECTED, &wifi_event_ap_staconnected_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_AP_STADISCONNECTED, &wifi_event_ap_stadisconnected_handler, NULL, NULL));

    return softap_netif;
}
#endif // CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SOFTAP
