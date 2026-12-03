/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>

/* Host power-save feature is not used by iot_bridge; bus is always reachable. */
static inline bool eh_cp_host_ps_reachable(void)
{
    return true;
}
