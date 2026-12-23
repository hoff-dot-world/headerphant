/**
 * @file pool.h
 * @author you
 * @brief Fixed-size pool allocator exercise.
 *
 * If you've tackled arenas, this one should
 * come naturally to you also. With an arena
 * we handed out variable sized chunks. Well,
 * a memory pool is conceptually similar, except
 * we hand out fixed-size chunks. We can also free
 * chunks and re-use them later!
 *
 * You can't do this in an arena because there is
 * no bookkeeping; no way to know the individual
 * object allocation size, and the pointer just
 * increments. But with memory pools we add an
 * extra bit of bookkeeping called a 'free list'
 * to keep track of the chunks which have been
 * freed. Because everything is fixed-size,
 * this is rather easy and avoids
 * memory fragmentation.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PREFIX "\n[CODE - DEBUG] |"

typedef enum {
	POOL_ERR_OK,
	POOL_ERR_ALLOC,
	POOL_ERR_IVARG,
	POOL_ERR_INTERNAL,
	POOL_ERR_NOTFOUND
} pool_err_e;

/**
 * @brief Fixed number of slots that can be returned and reused individually.
 * @req
 * - `pool_err_e err`: Status of the last call, including `POOL_ERR_OK`.
 */
typedef struct pool_s {
	int initialised;
	pool_err_e err;
	size_t chunk_size;
	size_t n;
	size_t len;
	void *data;
	void *head;
} pool_t;

static inline void init_pool_data(pool_t *const pool, const size_t n, const size_t chunk){
	if(chunk > SIZE_MAX / n || n > UINT32_MAX / chunk){
		pool->err = POOL_ERR_IVARG;
		return;
	}

	pool->data = malloc(chunk * n);
	if(!pool->data){
		pool->err = POOL_ERR_ALLOC;
		return;
	}

	uint8_t* ptr = pool->data;
	uint32_t* data = NULL;
	size_t max = n * chunk;
	for(size_t i = 0; i < max; i+=chunk){
		if(i + chunk < max){
			data = (uint32_t*)ptr;
			*data = i + chunk;
			ptr += chunk;
			// printf("Wrote %zu in %zu\n", i, i / chunk);
		}
	}

	data = (uint32_t*)ptr;
	*data = UINT32_MAX;

	pool->chunk_size = chunk;
	pool->n = n;
	pool->len = 0;
	pool->err = POOL_ERR_OK;
	pool->head = pool->data;
}

/**
 * @brief Initialize a pool in caller-provided storage.
 * @param[out] pool Uninitialized or destroyed pool.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @post Reject zero sizes or overflow of n slots or n slot pointers with POOL_ERR_IVARG.
 * @post On allocation failure, release partial storage and set err to POOL_ERR_ALLOC.
 */
static inline void pool_pinit(pool_t *const pool, const size_t n, const size_t chunk){
	if(n == 0 || chunk == 0 ){
		pool->err = POOL_ERR_IVARG;
		return;
	}

	size_t chunk_size = chunk;

	if(chunk < sizeof(uint32_t))
		chunk_size = sizeof(uint32_t);

	init_pool_data(pool, n, chunk_size);
}

/**
 * @brief Allocate and initialize a pool with all slots available.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @return Pool with status from pool_pinit, or NULL if the object cannot be allocated.
 */
static inline pool_t *pool_init(const size_t n, const size_t chunk){
	// printf("%s n = %zu, c = %zu\n", PREFIX, n, chunk);
	pool_t *pool = malloc(sizeof(pool_t));
	if(!pool) {
		return NULL;
	}

	if(n == 0 || chunk == 0 || chunk > SIZE_MAX / n || n > SIZE_MAX / chunk){
		pool->err = POOL_ERR_IVARG;
		return pool;
	}

	size_t chunk_size = chunk;
	if(chunk < sizeof(uint32_t))
		chunk_size = sizeof(uint32_t);

	init_pool_data(pool, n, chunk_size);
	return pool;
}

/**
 * @brief Release all pool storage, including slots still in use.
 * @param[in,out] pool Initialized pool or NULL.
 * @param[in] free_self Free the pool object if true or reset it if false.
 */
static inline void pool_destroy(pool_t *const pool, const bool free_self){
	if(pool){
		// printf("%s OK 1", PREFIX);
		if(pool->err != POOL_ERR_IVARG)
			free(pool->data);


		if(free_self){
			// printf("%s OK 2", PREFIX);
			free(pool);
			return;
		}

		pool->chunk_size = 0;
		pool->n = 0;
		pool->err = POOL_ERR_OK;
		pool->len = 0;
		pool->head = NULL;
	}
}

/**
 * @brief Reserve one distinct writable slot without moving other slots.
 * @param[in,out] pool Initialized pool.
 * @return A slot of chunk bytes, or NULL with POOL_ERR_INTERNAL if exhausted.
 * @post For chunk equal to sizeof(T), each slot must meet the alignment of T
 * for types up to and including max_align_t.
 */
static inline void *pool_alloc(pool_t *const pool){
	if(!pool || !pool->data){
		return NULL;
	}

	if(pool->len == pool->n || pool->head == NULL){
		pool->err = POOL_ERR_INTERNAL;
		return NULL;
	}

	uint32_t *id_p = (uint32_t*)pool->head;
	// printf("\nNext pool is slot #%zu\n", *id_p / pool->chunk_size);
	uint8_t *pos = pool->head;
	pool->len++;

	if(pool->len == pool->n){
		// printf("All slots are taken now.\n");
		pool->head = NULL;
		return pos;
	}

	pool->head = (uint8_t*)pool->data + *id_p;
	return pos;
}

/**
 * @brief Validate a slot in constant time and release it without disturbing other live slots.
 * @param[in,out] pool Initialized pool.
 * @param[in] obj Start of a live slot returned by pool_alloc.
 * @post Foreign and interior pointers set POOL_ERR_NOTFOUND without making a slot available.
 */
static inline void pool_free(pool_t *const pool, void *const obj){
	if(!pool || !pool->data){
		return;
	}

	uintptr_t diff = (uintptr_t)obj - (uintptr_t)pool->data;

	// printf("%s diff is %lu\n", PREFIX, diff);
	if(diff >= pool->n * pool->chunk_size || diff % pool->chunk_size != 0){
		// printf("%s Not found !\n", PREFIX);
		// printf("%s n * c = %zu | c = %zu\n", PREFIX, pool->n * pool->chunk_size, pool->chunk_size);
		pool->err = POOL_ERR_NOTFOUND;
		return;
	}

	if(pool->head){
		uintptr_t previous_head_id = (uintptr_t)pool->head - (uintptr_t)pool->data;
		uint32_t *header = obj;
		*header = previous_head_id;
	}

	pool->head = (uint8_t *)pool->data + diff;
	pool->len--;
	pool->err = POOL_ERR_OK;
}
