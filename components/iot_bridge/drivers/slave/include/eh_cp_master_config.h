/*
 * SPDX-FileCopyrightText: 2025-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef EH_CP_MASTER_CONFIG_H
#define EH_CP_MASTER_CONFIG_H

#include "sdkconfig.h"
#include "eh_tlv_tags.h"
#include "eh_cp_idf_compat.h"

/* Bridge slave uses unified v3.1.0 wire protocol (V1 12B hdr + TLV V2) */
#define EH_CP_HOST_TYPE_MCU                     1
#define EH_CP_HOST_TYPE_LINUX                   0
#define EH_CP_HOST_TYPE_LINUX_802_3             0

#define EH_CP_RPC_V1                            0
#define EH_CP_RPC_V2                            1
#define EH_CP_RPC_V3                            0
#define EH_CP_RPC_WIRE_VERSION                  ESP_HOSTED_RPC_VERSION_V2

#define EH_CP_FEAT_HOST_PS_READY                0
#define EH_CP_FEAT_HOST_PS_UNLOAD_BUS_WHILE_SLEEPING 0
#define EH_CP_PKT_STATS                         0
#define EH_CP_RAW_TP_ENABLED                    0
#define EH_CP_FUNC_PROFILING                    0
#define EH_CP_AUTO_FEAT_INIT                    0

/* Task config mapped from iot_bridge driver Kconfig */
#ifndef CONFIG_ESP_HOSTED_DEFAULT_TASK_STACK_SIZE
#  ifdef CONFIG_ESP_DEFAULT_TASK_STACK_SIZE
#    define CONFIG_ESP_HOSTED_DEFAULT_TASK_STACK_SIZE CONFIG_ESP_DEFAULT_TASK_STACK_SIZE
#  else
#    define CONFIG_ESP_HOSTED_DEFAULT_TASK_STACK_SIZE 4096
#  endif
#endif

#ifndef CONFIG_ESP_HOSTED_TASK_PRIORITY_DEFAULT
#  ifdef CONFIG_ESP_DEFAULT_TASK_PRIO
#    define CONFIG_ESP_HOSTED_TASK_PRIORITY_DEFAULT CONFIG_ESP_DEFAULT_TASK_PRIO
#  else
#    define CONFIG_ESP_HOSTED_TASK_PRIORITY_DEFAULT 22
#  endif
#endif

#define EH_CP_TASK_STACK_SIZE                   CONFIG_ESP_HOSTED_DEFAULT_TASK_STACK_SIZE
#define EH_CP_TASK_PRIO_DEFAULT                 CONFIG_ESP_HOSTED_TASK_PRIORITY_DEFAULT

/* Transport selection mapped from iot_bridge netif Kconfig */
#if defined(CONFIG_BRIDGE_EXTERNAL_NETIF_SPI) || defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SPI)
#  ifndef CONFIG_EH_TRANSPORT_CP_SPI
#    define CONFIG_EH_TRANSPORT_CP_SPI          1
#  endif
#  define EH_CP_TRANSPORT_SPI                   1
#  define EH_CP_TRANSPORT_SDIO                  0
#elif defined(CONFIG_BRIDGE_EXTERNAL_NETIF_SDIO) || defined(CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SDIO)
#  ifndef CONFIG_EH_TRANSPORT_CP_SDIO
#    define CONFIG_EH_TRANSPORT_CP_SDIO         1
#  endif
#  define EH_CP_TRANSPORT_SPI                   0
#  define EH_CP_TRANSPORT_SDIO                  1
#else
#  define EH_CP_TRANSPORT_SPI                   0
#  define EH_CP_TRANSPORT_SDIO                  0
#endif

#define EH_CP_TRANSPORT_SPI_HD                  0
#define EH_CP_TRANSPORT_UART                    0
#define EH_CP_TRANSPORT_USB_OTG_DEVICE          0

/* Checksum */
#if (EH_CP_TRANSPORT_SPI && defined(CONFIG_BRIDGE_SLAVE_SPI_CHECKSUM)) || \
    (EH_CP_TRANSPORT_SDIO && defined(CONFIG_ESP_SDIO_CHECKSUM))
#  define EH_CP_CHECKSUM                        1
#else
#  define EH_CP_CHECKSUM                        0
#endif

/* SPI slave configuration */
#if EH_CP_TRANSPORT_SPI
#  define CONFIG_EH_TRANSPORT_CP_SPI_CONTROLLER_NUM CONFIG_BRIDGE_SLAVE_SPI_CONTROLLER_NUM
#  define CONFIG_EH_TRANSPORT_CP_SPI_MODE_VALUE     CONFIG_BRIDGE_SLAVE_SPI_MODE_VALUE
#  define CONFIG_EH_TRANSPORT_CP_SPI_GPIO_MOSI      CONFIG_GPIO_MOSI
#  define CONFIG_EH_TRANSPORT_CP_SPI_GPIO_MISO      CONFIG_GPIO_MISO
#  define CONFIG_EH_TRANSPORT_CP_SPI_GPIO_CLK       CONFIG_GPIO_SCLK
#  define CONFIG_EH_TRANSPORT_CP_SPI_GPIO_CS        CONFIG_GPIO_CS
#  define CONFIG_EH_TRANSPORT_CP_SPI_GPIO_HANDSHAKE CONFIG_ESP_SPI_GPIO_HANDSHAKE
#  define CONFIG_EH_TRANSPORT_CP_SPI_GPIO_DATA_READY CONFIG_ESP_SPI_GPIO_DATA_READY
#  define CONFIG_EH_TRANSPORT_CP_SPI_GPIO_RESET     CONFIG_BRIDGE_SLAVE_SPI_GPIO_RESET
#  ifdef CONFIG_BRIDGE_SLAVE_SPI_DEASSERT_HS_ON_CS
#    define CONFIG_EH_TRANSPORT_CP_SPI_DEASSERT_HS_ON_CS 1
#  endif
#  ifndef CONFIG_ESP_TX_Q_SIZE
#    define CONFIG_ESP_TX_Q_SIZE                    CONFIG_ESP_SPI_TX_Q_SIZE
#  endif
#  ifndef CONFIG_ESP_RX_Q_SIZE
#    define CONFIG_ESP_RX_Q_SIZE                    CONFIG_ESP_SPI_RX_Q_SIZE
#  endif
#  define EH_CP_SPI_CONTROLLER                  CONFIG_EH_TRANSPORT_CP_SPI_CONTROLLER_NUM
#  define EH_CP_SPI_MODE                        CONFIG_EH_TRANSPORT_CP_SPI_MODE_VALUE
#  define EH_CP_SPI_PIN_MOSI                    CONFIG_EH_TRANSPORT_CP_SPI_GPIO_MOSI
#  define EH_CP_SPI_PIN_MISO                    CONFIG_EH_TRANSPORT_CP_SPI_GPIO_MISO
#  define EH_CP_SPI_PIN_CLK                     CONFIG_EH_TRANSPORT_CP_SPI_GPIO_CLK
#  define EH_CP_SPI_PIN_CS                      CONFIG_EH_TRANSPORT_CP_SPI_GPIO_CS
#  define EH_CP_SPI_PIN_HANDSHAKE               CONFIG_EH_TRANSPORT_CP_SPI_GPIO_HANDSHAKE
#  define EH_CP_SPI_PIN_DATA_READY              CONFIG_EH_TRANSPORT_CP_SPI_GPIO_DATA_READY
#  define EH_CP_SPI_PIN_RESET                   CONFIG_EH_TRANSPORT_CP_SPI_GPIO_RESET
#endif

/* SDIO slave configuration */
#if EH_CP_TRANSPORT_SDIO
#  ifdef CONFIG_BRIDGE_SLAVE_SDIO_MODE_SW_AGGR
#    define CONFIG_EH_TRANSPORT_CP_SDIO_MODE_SW_AGGR 1
#    define EH_CP_SDIO_TX_MODE                  EH_SDIO_CFG_TXMODE_SW_AGGR
#    define EH_CP_SDIO_SW_AGGR                  1
#    define EH_CP_SDIO_STREAMING_MODE           1
#  elif defined(CONFIG_BRIDGE_SLAVE_SDIO_MODE_STREAM)
#    define CONFIG_EH_TRANSPORT_CP_SDIO_MODE_STREAM 1
#    define EH_CP_SDIO_TX_MODE                  EH_SDIO_CFG_TXMODE_STREAM
#    define EH_CP_SDIO_SW_AGGR                  0
#    define EH_CP_SDIO_STREAMING_MODE           1
#  else
#    define CONFIG_EH_TRANSPORT_CP_SDIO_MODE_PACKET 1
#    define EH_CP_SDIO_TX_MODE                  EH_SDIO_CFG_TXMODE_PACKET
#    define EH_CP_SDIO_SW_AGGR                  0
#    define EH_CP_SDIO_STREAMING_MODE           0
#  endif

#  define EH_CP_SDIO_PIN_CMD                    CONFIG_BRIDGE_SLAVE_SDIO_PIN_CMD
#  define EH_CP_SDIO_PIN_CLK                    CONFIG_BRIDGE_SLAVE_SDIO_PIN_CLK
#  define EH_CP_SDIO_PIN_D0                     CONFIG_BRIDGE_SLAVE_SDIO_PIN_D0
#  define EH_CP_SDIO_PIN_D1                     CONFIG_BRIDGE_SLAVE_SDIO_PIN_D1
#  define EH_CP_SDIO_PIN_D2                     CONFIG_BRIDGE_SLAVE_SDIO_PIN_D2
#  define EH_CP_SDIO_PIN_D3                     CONFIG_BRIDGE_SLAVE_SDIO_PIN_D3
#  define EH_CP_SDIO_PIN_RESET                  CONFIG_BRIDGE_SLAVE_SDIO_GPIO_RESET
#  define EH_CP_SDIO_TX_QUEUE_SIZE              CONFIG_BRIDGE_SLAVE_SDIO_TX_Q_SIZE
#  define EH_CP_SDIO_RX_QUEUE_SIZE              CONFIG_BRIDGE_SLAVE_SDIO_RX_Q_SIZE

#  ifdef CONFIG_BRIDGE_SLAVE_SDIO_HIGH_SPEED
#    define EH_CP_SDIO_HIGH_SPEED               1
#    define EH_CP_SDIO_CLOCK_FREQ_KHZ           40000
#  else
#    define EH_CP_SDIO_HIGH_SPEED               0
#    define EH_CP_SDIO_CLOCK_FREQ_KHZ           20000
#  endif

#  if defined(CONFIG_BRIDGE_SLAVE_SDIO_NSEND_PSAMPLE)
#    define EH_CP_SDIO_SAMPLING_PHASE           "nsend_psample"
#    define EH_CP_SDIO_TIMING                   SDIO_SLAVE_TIMING_NSEND_PSAMPLE
#  elif defined(CONFIG_BRIDGE_SLAVE_SDIO_PSEND_NSAMPLE)
#    define EH_CP_SDIO_SAMPLING_PHASE           "psend_nsample"
#    define EH_CP_SDIO_TIMING                   SDIO_SLAVE_TIMING_PSEND_NSAMPLE
#  elif defined(CONFIG_BRIDGE_SLAVE_SDIO_NSEND_NSAMPLE)
#    define EH_CP_SDIO_SAMPLING_PHASE           "nsend_nsample"
#    define EH_CP_SDIO_TIMING                   SDIO_SLAVE_TIMING_NSEND_NSAMPLE
#  else
#    define EH_CP_SDIO_SAMPLING_PHASE           "psend_psample"
#    define EH_CP_SDIO_TIMING                   SDIO_SLAVE_TIMING_PSEND_PSAMPLE
#  endif
#endif

#define EH_CP_TX_PRIORITY_QUEUES                0
#define EH_CP_RX_PRIORITY_QUEUES                0

#endif /* EH_CP_MASTER_CONFIG_H */
