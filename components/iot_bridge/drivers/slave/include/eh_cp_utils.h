/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"

static inline void eh_cp_utils_log_mem_stats(const char *tag, const char *stage)
{
    ESP_LOGD(tag, "[mem:%s] free=%" PRIu32 " min=%" PRIu32,
             stage ? stage : "snapshot",
             esp_get_free_heap_size(),
             esp_get_minimum_free_heap_size());
}
