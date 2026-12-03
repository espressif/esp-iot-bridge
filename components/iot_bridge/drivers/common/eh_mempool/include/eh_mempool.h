/*
 * SPDX-FileCopyrightText: 2015-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __EH_TRANSPORT_MEMPOOL_H__
#define __EH_TRANSPORT_MEMPOOL_H__

#include <string.h>
#include <stdio.h>
#include <stdint.h>

#include "sdkconfig.h"

/* Real block pool. CONFIG_ESP_CACHE_MALLOC is the co-processor switch;
 * the host SDIO switch opts into the same implementation. */
#if defined(CONFIG_ESP_CACHE_MALLOC) || defined(CONFIG_BRIDGE_HOST_SDIO_USE_MEMPOOL)
#define EH_MEMPOOL_PREALLOC 1
#endif

#ifdef EH_MEMPOOL_PREALLOC
#include "eh_mempool_ll.h"
struct hosted_mempool {
	struct eh_mp_mempool *pool;
	uint8_t *heap;
	uint8_t static_heap;
	size_t num_blocks;
	size_t block_size;
};
#endif

#define MEM_DUMP(s) \
    printf("%s free:%lu min-free:%lu lfb-dma:%u lfb-def:%u lfb-8bit:%u\n", s, \
                  esp_get_free_heap_size(), esp_get_minimum_free_heap_size(), \
                  heap_caps_get_largest_free_block(MALLOC_CAP_DMA),\
                  heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT),\
                  heap_caps_get_largest_free_block(MALLOC_CAP_8BIT))

#define MEMPOOL_OK                       0
#define MEMPOOL_FAIL                     -1

#define CALLOC(x,y)                      calloc(x,y)
#define MALLOC(x)                        malloc(x)

#if defined(CONFIG_BRIDGE_DRIVER_ROLE_HOST)
#include "eh_host_port_dma.h"
#define MEM_ALLOC(x)                     eh_host_port_dma_alloc(x)
#else
#include "esp_heap_caps.h"
#define MEM_ALLOC(x)                     heap_caps_malloc(x, MALLOC_CAP_DMA)
#endif

#define FREE(x) do {                     \
	if (x) {                             \
		free(x);                         \
		x = NULL;                        \
	}                                    \
} while(0);

#define MEMPOOL_NAME_STR_SIZE            32

#define MEMPOOL_ALIGNMENT_BYTES          4
#define MEMPOOL_ALIGNMENT_MASK           (MEMPOOL_ALIGNMENT_BYTES-1)
#define IS_MEMPOOL_ALIGNED(VAL)          (!((VAL)& MEMPOOL_ALIGNMENT_MASK))
#define MEMPOOL_ALIGNED(VAL)             ((VAL) + MEMPOOL_ALIGNMENT_BYTES - \
                                             ((VAL)& MEMPOOL_ALIGNMENT_MASK))

#define MEMSET_REQUIRED                  1
#define MEMSET_NOT_REQUIRED              0

struct hosted_mempool * hosted_mempool_create(void *pre_allocated_mem,
		size_t pre_allocated_mem_size, size_t num_blocks, size_t block_size);
void hosted_mempool_destroy(struct hosted_mempool *mempool);
void * hosted_mempool_alloc(struct hosted_mempool *mempool,
		size_t nbytes, uint8_t need_memset);
int hosted_mempool_free(struct hosted_mempool *mempool, void *mem);

#endif
