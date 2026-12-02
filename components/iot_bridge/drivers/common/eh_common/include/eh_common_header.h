/*
 * SPDX-FileCopyrightText: 2025-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ESP_HOSTED_COMMON_HEADER__H
#define __ESP_HOSTED_COMMON_HEADER__H

/* eh_common_header.h — V1 wire header (12 bytes). See eh_common_header_v2.h for V2. */

/* Define to debug drops / out-of-seq packets. */
/* #define ESP_PKT_NUM_DEBUG  1 */

struct esp_payload_header {
	uint8_t          if_type:4;
	uint8_t          if_num:4;
	uint8_t          flags;
	uint16_t         len;
	uint16_t         offset;
	uint16_t         checksum;
	uint16_t         seq_num;
	uint8_t          throttle_cmd:2;
	uint8_t          rx_credit:6;     /* UART, CP to host: see eh_frame.h */
#ifdef ESP_PKT_NUM_DEBUG
	uint16_t         pkt_num;
#endif
	/* Position of union field has to always be last,
	 * this is required for hci_pkt_type */
	union {
		uint8_t      reserved3;
		uint8_t      hci_pkt_type;  /* Packet type for HCI interface */
		uint8_t      priv_pkt_type; /* Packet type for priv interface */
	};
	/* Do not add anything here */
} __attribute__((packed));

/* ── ESP Payload Header Flags (used in both V1 and V2) ─────────────────── */
#define MORE_FRAGMENT                             (1 << 0)
#define FLAG_WAKEUP_PKT                           (1 << 1)
#define FLAG_POWER_SAVE_STARTED                   (1 << 2)
#define FLAG_POWER_SAVE_STOPPED                   (1 << 3)
/* esp-iot-bridge extension: notify host of DHCPS link reset (unused bit 4) */
#define BRIDGE_FLAG_DHCPS_CHANGED                 (1 << 4)

/* Field widths: throttle_cmd is 2 bits, rx_credit 6 bits (modulo 64). */
#define THROTTLE_CMD_MASK                         0x03u
#define RX_CREDIT_MASK                            0x3Fu
#define EH_FRAME_FLOW_CTRL_NC                     0
#define EH_FRAME_FLOW_CTRL_ON                     1
#define EH_FRAME_FLOW_CTRL_OFF                    2

#define EH_ESP_PAYLOAD_HEADER_OFFSET              sizeof(struct esp_payload_header)

#define EH_FRAME_V1_MIN_OFFSET_BYTES                 (sizeof(struct esp_payload_header))
/* Padding a sender may add between the header and the payload. */
#define EH_FRAME_MAX_PAD_BYTES                       7
#define EH_FRAME_V1_MAX_OFFSET_WITH_PADDING_BYTES    (sizeof(struct esp_payload_header) + EH_FRAME_MAX_PAD_BYTES)

#endif /* __ESP_HOSTED_COMMON_HEADER__H */
