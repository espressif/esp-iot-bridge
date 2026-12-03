/*
 * SPDX-FileCopyrightText: 2024-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef EH_TLV_DEFS_H
#define EH_TLV_DEFS_H

/* TLV group flags — esp-iot-bridge uses unified v3.1.0 TLV V2 wire format
 * (shared between Linux kmod v3.1.0 and MCU Host v3.1.0). */

#ifdef CONFIG_ESP_HOSTED_TLV_V1
#  define EH_TLV_V1  1
#else
#  define EH_TLV_V1  0
#endif

#ifndef EH_TLV_V2
#  define EH_TLV_V2  1
#endif

#ifdef CONFIG_ESP_HOSTED_TLV_V3
#  define EH_TLV_V3  1
#else
#  define EH_TLV_V3  0
#endif

#endif /* EH_TLV_DEFS_H */
