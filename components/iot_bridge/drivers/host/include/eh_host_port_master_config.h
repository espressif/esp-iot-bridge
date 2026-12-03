/*
 * SPDX-FileCopyrightText: 2025-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __PORT_ESP_HOSTED_HOST_CONFIG_H__
#define __PORT_ESP_HOSTED_HOST_CONFIG_H__

#include "sdkconfig.h"

#ifndef EH_GPIO_LOW
#define EH_GPIO_LOW   0
#endif
#ifndef EH_GPIO_HIGH
#define EH_GPIO_HIGH  1
#endif

#define EH_HOST_ENABLED 1
#define EH_HOST_TYPE_MCU 1
#define EH_HOST_TYPE_POSIX 0
#define EH_HOST_TYPE_LINUX_KMOD 0
#define EH_HOST_TRANSPORT_MCU 1

/* Auto-init and RPC/feature layers are disabled in iot_bridge pure L2 transport mode */
#define EH_HOST_AUTO_FEAT_INIT              0
#define EH_HOST_VSERIAL_MCU                 0
#define EH_HOST_VSERIAL_MCU_READY           0
#define EH_HOST_VSERIAL_LINUX               0
#define EH_HOST_VSERIAL_LINUX_READY         0
#define EH_HOST_FEAT_RPC                    0
#define EH_HOST_FEAT_RPC_READY              0
#define EH_HOST_FEAT_RPC_EXT_V2             0
#define EH_HOST_FEAT_RPC_EXT_V2_READY       0
#define EH_HOST_FEAT_WIFI                   0
#define EH_HOST_FEAT_WIFI_READY             0
#define EH_HOST_FEAT_BT                     0
#define EH_HOST_FEAT_BT_READY               0
#define EH_HOST_FEAT_NW_SPLIT               0
#define EH_HOST_FEAT_NW_SPLIT_READY         0
#define EH_HOST_FEAT_POWER_SAVE             0
#define EH_HOST_FEAT_POWER_SAVE_READY       0
#define EH_HOST_FEAT_MEM_MONITOR            0
#define EH_HOST_FEAT_PEER_DATA              0
#define EH_HOST_FEAT_GPIO_EXP               0
#define EH_HOST_FEAT_CP_EXT_COEX            0
#define EH_HOST_FEAT_SYSTEM                 0
#define EH_HOST_FEAT_OPENTHREAD             0
#define EH_HOST_USB_STACK_CDC_ACM           0
#define EH_HOST_USB_STACK_CHERRYUSB         0
#define EH_HOST_USB_RNDIS                   0
#define EH_HOST_TRANSPORT_BUS_SPI_HD        0
#define EH_HOST_TRANSPORT_BUS_UART          0
#define EH_HOST_TRANSPORT_BUS_USB           0
#define EH_HOST_PORT_SPI_HD_HOST_INTERFACE  0
#define EH_HOST_PORT_UART_HOST_TRANSPORT    0
#define EH_HOST_PORT_USB_HOST_TRANSPORT     0
#define EH_HOST_PORT_PS_ALLOWED             0
#define EH_HOST_PORT_WAKEUP_GPIO_PIN        -1
#define EH_HOST_PORT_WAKEUP_GPIO_LEVEL      1
#define EH_HOST_PORT_HAS_USB                0
#define EH_HOST_PORT_HAS_GPIO_INTR          1
#define EH_HOST_PORT_TEST_RAW_TP            0
#define EH_HOST_PORT_TEST_RAW_TP_DIR        0
#define EH_HOST_PKT_STATS                   0
#define EH_HOST_PORT_WIFI_TX_DATA_THROTTLE_EN             0
#define EH_HOST_PORT_WIFI_TX_DATA_THROTTLE_LOW_THRESHOLD  0
#define EH_HOST_PORT_WIFI_TX_DATA_THROTTLE_HIGH_THRESHOLD 0

#ifndef ESP_TEST_RAW_TP_NONE
#define ESP_TEST_RAW_TP_NONE                0
#define ESP_TEST_RAW_TP                     (1 << 0)
#define ESP_TEST_RAW_TP__ESP_TO_HOST        (1 << 1)
#define ESP_TEST_RAW_TP__HOST_TO_ESP        (1 << 2)
#define ESP_TEST_RAW_TP__BIDIRECTIONAL      (1 << 3)
#endif

/* Task tuning */
#ifdef CONFIG_ESP_DEFAULT_TASK_STACK_SIZE
#  define EH_HOST_PORT_DFLT_TASK_STACK      CONFIG_ESP_DEFAULT_TASK_STACK_SIZE
#  define EH_HOST_DEFLT_TASK_STACK_BYTES    CONFIG_ESP_DEFAULT_TASK_STACK_SIZE
#else
#  define EH_HOST_PORT_DFLT_TASK_STACK      4096
#  define EH_HOST_DEFLT_TASK_STACK_BYTES    4096
#endif

#ifdef CONFIG_ESP_DEFAULT_TASK_PRIO
#  define EH_HOST_DEFLT_TASK_PRIORITY       CONFIG_ESP_DEFAULT_TASK_PRIO
#else
#  define EH_HOST_DEFLT_TASK_PRIORITY       22
#endif
#define EH_HOST_PORT_DFLT_TASK_FROM_SPIRAM  0

#define EH_HOST_PORT_WEAK_REF __attribute__((weak))

#define EH_HOST_PORT_TRANSPORT_NONE         0
#define EH_HOST_PORT_TRANSPORT_SDIO         1
#define EH_HOST_PORT_TRANSPORT_SPI_HD       2
#define EH_HOST_PORT_TRANSPORT_SPI          3
#define EH_HOST_PORT_TRANSPORT_UART         4
#define EH_HOST_PORT_TRANSPORT_USB          5

#ifndef H_TRANSPORT_NONE
#define H_TRANSPORT_NONE                    EH_HOST_PORT_TRANSPORT_NONE
#define H_TRANSPORT_SDIO                    EH_HOST_PORT_TRANSPORT_SDIO
#define H_TRANSPORT_SPI_HD                  EH_HOST_PORT_TRANSPORT_SPI_HD
#define H_TRANSPORT_SPI                     EH_HOST_PORT_TRANSPORT_SPI
#define H_TRANSPORT_UART                    EH_HOST_PORT_TRANSPORT_UART
#define H_TRANSPORT_USB                     EH_HOST_PORT_TRANSPORT_USB
#define H_TRANSPORT_IN_USE                  EH_HOST_PORT_TRANSPORT_IN_USE
#define H_GPIO_PORT_RESET                   EH_HOST_PORT_GPIO_PORT_RESET
#define H_GPIO_PIN_RESET                    EH_HOST_PORT_GPIO_PIN_RESET
#endif

#define EH_HOST_PORT_GPIO_LOW               0
#define EH_HOST_PORT_GPIO_HIGH              1
#define EH_HOST_PORT_ENABLE                 1
#define EH_HOST_PORT_DISABLE                0

#define EH_HOST_PORT_FREE_PTR_WITH_FUNC(FreeFunc, FreePtr) do { \
    if (FreeFunc && FreePtr) {                                  \
        FreeFunc(FreePtr);                                      \
        FreePtr = NULL;                                         \
    }                                                           \
} while (0)

#define EH_HOST_PORT_FREE(FreePtr) do { \
    if (FreePtr) {                      \
        free(FreePtr);                  \
        FreePtr = NULL;                 \
    }                                   \
} while (0)

/* Allow any ESP slave target (verify_chip_match returns 0 when auto-detect) */
#define EH_HOST_CP_TARGET_ESP32             0
#define EH_HOST_CP_TARGET_ESP32S2           0
#define EH_HOST_CP_TARGET_ESP32C3           0
#define EH_HOST_CP_TARGET_ESP32S3           0
#define EH_HOST_CP_TARGET_ESP32C2           0
#define EH_HOST_CP_TARGET_ESP32C6           0
#define EH_HOST_CP_TARGET_ESP32C5           0
#define EH_HOST_CP_TARGET_ESP32S31          0

/* Transport bus selection from iot_bridge Kconfig */
#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_SPI) || defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SPI)
#  ifndef CONFIG_ESP_HOSTED_HOST_TRANSPORT_BUS_SPI
#    define CONFIG_ESP_HOSTED_HOST_TRANSPORT_BUS_SPI 1
#  endif
#  define EH_HOST_TRANSPORT_BUS_SPI         1
#  define EH_HOST_TRANSPORT_BUS_SDIO        0
#  define EH_HOST_PORT_TRANSPORT_IN_USE     EH_HOST_PORT_TRANSPORT_SPI

#  ifdef CONFIG_BRIDGE_HOST_SPI_HS_ACTIVE_LOW
#    define EH_HOST_PORT_HANDSHAKE_ACTIVE_HIGH 0
#  else
#    define EH_HOST_PORT_HANDSHAKE_ACTIVE_HIGH 1
#  endif
#  ifdef CONFIG_BRIDGE_HOST_SPI_DR_ACTIVE_LOW
#    define EH_HOST_PORT_DATAREADY_ACTIVE_HIGH 0
#  else
#    define EH_HOST_PORT_DATAREADY_ACTIVE_HIGH 1
#  endif

#  if EH_HOST_PORT_HANDSHAKE_ACTIVE_HIGH
#    define EH_HOST_PORT_HS_VAL_ACTIVE      EH_GPIO_HIGH
#    define EH_HOST_PORT_HS_VAL_INACTIVE    EH_GPIO_LOW
#  else
#    define EH_HOST_PORT_HS_VAL_ACTIVE      EH_GPIO_LOW
#    define EH_HOST_PORT_HS_VAL_INACTIVE    EH_GPIO_HIGH
#  endif

#  if EH_HOST_PORT_DATAREADY_ACTIVE_HIGH
#    define EH_HOST_PORT_DR_VAL_ACTIVE      EH_GPIO_HIGH
#    define EH_HOST_PORT_DR_VAL_INACTIVE    EH_GPIO_LOW
#  else
#    define EH_HOST_PORT_DR_VAL_ACTIVE      EH_GPIO_LOW
#    define EH_HOST_PORT_DR_VAL_INACTIVE    EH_GPIO_HIGH
#  endif

#  define EH_HOST_PORT_SPI_GPIO_MOSI_Port       NULL
#  define EH_HOST_PORT_SPI_GPIO_MOSI_Pin        CONFIG_BRIDGE_HOST_SPI_MOSI_GPIO
#  define EH_HOST_PORT_SPI_GPIO_MISO_Port       NULL
#  define EH_HOST_PORT_SPI_GPIO_MISO_Pin        CONFIG_BRIDGE_HOST_SPI_MISO_GPIO
#  define EH_HOST_PORT_SPI_GPIO_SCLK_Port       NULL
#  define EH_HOST_PORT_SPI_GPIO_SCLK_Pin        CONFIG_BRIDGE_HOST_SPI_CLK_GPIO
#  define EH_HOST_PORT_SPI_GPIO_CS_Port         NULL
#  define EH_HOST_PORT_SPI_GPIO_CS_Pin          CONFIG_BRIDGE_HOST_SPI_CS_GPIO
#  define EH_HOST_PORT_SPI_GPIO_HANDSHAKE_Port  NULL
#  define EH_HOST_PORT_SPI_GPIO_HANDSHAKE_Pin   CONFIG_BRIDGE_HOST_SPI_HANDSHAKE_GPIO
#  define EH_HOST_PORT_SPI_GPIO_DATA_READY_Port NULL
#  define EH_HOST_PORT_SPI_GPIO_DATA_READY_Pin  CONFIG_BRIDGE_HOST_SPI_DATA_READY_GPIO
#  define EH_HOST_PORT_SPI_TX_Q                 CONFIG_BRIDGE_HOST_SPI_TX_Q_SIZE
#  define EH_HOST_PORT_SPI_RX_Q                 CONFIG_BRIDGE_HOST_SPI_RX_Q_SIZE
#  define EH_HOST_PORT_SPI_MODE                 CONFIG_BRIDGE_HOST_SPI_MODE
#  define EH_HOST_PORT_SPI_FD_CLK_MHZ           CONFIG_BRIDGE_HOST_SPI_CLK_MHZ
#  define EH_HOST_PORT_TRANSPORT_QUEUE_SIZE     CONFIG_BRIDGE_HOST_SPI_TX_Q_SIZE
#elif defined(CONFIG_BRIDGE_EXTERNAL_NETIF_SDIO) || defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SDIO)
#  ifndef CONFIG_ESP_HOSTED_HOST_TRANSPORT_BUS_SDIO
#    define CONFIG_ESP_HOSTED_HOST_TRANSPORT_BUS_SDIO 1
#  endif
#  define EH_HOST_TRANSPORT_BUS_SPI         0
#  define EH_HOST_TRANSPORT_BUS_SDIO        1
#  define EH_HOST_PORT_TRANSPORT_IN_USE     EH_HOST_PORT_TRANSPORT_SDIO

#  ifdef CONFIG_SOC_SDMMC_USE_GPIO_MATRIX
#    define EH_HOST_PORT_SDIO_SOC_USE_GPIO_MATRIX
#  endif

#  define EH_HOST_PORT_SDIO_CLOCK_FREQ_KHZ      CONFIG_BRIDGE_HOST_SDIO_CLK_KHZ
#  define EH_HOST_PORT_SDIO_BUS_WIDTH           CONFIG_BRIDGE_HOST_SDIO_BUS_WIDTH
#  define EH_HOST_PORT_SDMMC_HOST_SLOT          CONFIG_BRIDGE_HOST_SDIO_SLOT
#  define EH_HOST_PORT_SDIO_PORT_CLK            NULL
#  define EH_HOST_PORT_SDIO_PORT_CMD            NULL
#  define EH_HOST_PORT_SDIO_PORT_D0             NULL
#  define EH_HOST_PORT_SDIO_PORT_D1             NULL
#  define EH_HOST_PORT_SDIO_PORT_D2             NULL
#  define EH_HOST_PORT_SDIO_PORT_D3             NULL

#  ifdef EH_HOST_PORT_SDIO_SOC_USE_GPIO_MATRIX
#    define EH_HOST_PORT_SDIO_PIN_CLK           CONFIG_BRIDGE_HOST_SDIO_PIN_CLK
#    define EH_HOST_PORT_SDIO_PIN_CMD           CONFIG_BRIDGE_HOST_SDIO_PIN_CMD
#    define EH_HOST_PORT_SDIO_PIN_D0            CONFIG_BRIDGE_HOST_SDIO_PIN_D0
#    define EH_HOST_PORT_SDIO_PIN_D1            CONFIG_BRIDGE_HOST_SDIO_PIN_D1
#    if (EH_HOST_PORT_SDIO_BUS_WIDTH == 4)
#      define EH_HOST_PORT_SDIO_PIN_D2          CONFIG_BRIDGE_HOST_SDIO_PIN_D2
#      define EH_HOST_PORT_SDIO_PIN_D3          CONFIG_BRIDGE_HOST_SDIO_PIN_D3
#    else
#      define EH_HOST_PORT_SDIO_PIN_D2          -1
#      define EH_HOST_PORT_SDIO_PIN_D3          -1
#    endif
#  else
#    define EH_HOST_PORT_SDIO_PIN_CLK           -1
#    define EH_HOST_PORT_SDIO_PIN_CMD           -1
#    define EH_HOST_PORT_SDIO_PIN_D0            -1
#    define EH_HOST_PORT_SDIO_PIN_D1            -1
#    define EH_HOST_PORT_SDIO_PIN_D2            -1
#    define EH_HOST_PORT_SDIO_PIN_D3            -1
#  endif

#  define EH_HOST_PORT_SDIO_TX_Q                CONFIG_BRIDGE_HOST_SDIO_TX_Q_SIZE
#  define EH_HOST_PORT_SDIO_RX_Q                CONFIG_BRIDGE_HOST_SDIO_RX_Q_SIZE
#  define EH_HOST_PORT_SDIO_RX_STAGING_SLOTS    2

#  ifdef CONFIG_BRIDGE_HOST_SDIO_USE_MEMPOOL
#    define EH_HOST_PORT_SDIO_USE_MEMPOOL       1
#  else
#    define EH_HOST_PORT_SDIO_USE_MEMPOOL       0
#  endif

#  define EH_HOST_PORT_SDIO_HOST_STREAMING_MODE              1
#  define EH_HOST_PORT_SDIO_ALWAYS_HOST_RX_MAX_TRANSPORT_SIZE 2
#  define EH_HOST_PORT_SDIO_OPTIMIZATION_RX_NONE             3

#  ifndef CONFIG_ESP_HOSTED_HOST_SDIO_RX_STREAMING_MODE
#    define CONFIG_ESP_HOSTED_HOST_SDIO_RX_STREAMING_MODE    1
#  endif
#  define EH_HOST_PORT_SDIO_HOST_RX_MODE        EH_HOST_PORT_SDIO_HOST_STREAMING_MODE

#  define EH_HOST_PORT_SDIO_TX_LEN_TO_TRANSFER(x) (((x) + 3) & (~3))
#  define EH_HOST_PORT_SDIO_RX_LEN_TO_TRANSFER(x) (((x) + 3) & (~3))
#  define EH_HOST_PORT_SDIO_TX_BLOCK_ONLY_XFER  (1)
#  define EH_HOST_PORT_SDIO_RX_BLOCK_ONLY_XFER  (1)
#  define EH_HOST_PORT_SDIO_TX_BLOCKS_TO_TRANSFER(x) ((x) / ESP_BLOCK_SIZE)
#  define EH_HOST_PORT_SDIO_RX_BLOCKS_TO_TRANSFER(x) ((x) / ESP_BLOCK_SIZE)
#  define EH_HOST_PORT_TRANSPORT_QUEUE_SIZE     CONFIG_BRIDGE_HOST_SDIO_TX_Q_SIZE

#  ifdef CONFIG_BRIDGE_HOST_SDIO_PWR_CTRL_LDO
#    define EH_HOST_PORT_SDIO_PWR_CTRL_LDO      1
#    define EH_HOST_PORT_SDIO_PWR_CTRL_LDO_ID   CONFIG_BRIDGE_HOST_SDIO_PWR_CTRL_LDO_ID
#  else
#    define EH_HOST_PORT_SDIO_PWR_CTRL_LDO      0
#  endif
#endif

/* Reset GPIO and settle delay */
#ifdef CONFIG_BRIDGE_HOST_RESET_GPIO
#  define EH_HOST_PORT_GPIO_PIN_RESET           CONFIG_BRIDGE_HOST_RESET_GPIO
#else
#  define EH_HOST_PORT_GPIO_PIN_RESET           -1
#endif
#define EH_HOST_PORT_GPIO_PORT_RESET            NULL

#ifdef CONFIG_BRIDGE_HOST_RESET_SETTLE_MS
#  define EH_HOST_PORT_RESET_POST_DELAY_MS      CONFIG_BRIDGE_HOST_RESET_SETTLE_MS
#else
#  define EH_HOST_PORT_RESET_POST_DELAY_MS      1500
#endif

#define EH_HOST_PORT_CP_RESET_STRATEGY_ALWAYS              1
#define EH_HOST_PORT_CP_RESET_STRATEGY_ONLY_IF_NECESSARY   0
#define EH_HOST_TRANSPORT_RESTART_ON_FAILURE               0

#define EH_HOST_PORT_EVTGRP_BIT_FC_ALLOW_WIFI              BIT(0)
#define EH_HOST_PORT_PRE_FORMAT_NEWLINE_CHAR               ""
#define EH_HOST_PORT_POST_FORMAT_NEWLINE_CHAR              "\n"

#endif /* __PORT_ESP_HOSTED_HOST_CONFIG_H__ */
