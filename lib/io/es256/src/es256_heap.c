#include "lib/io/es256/src/es256_heap.h"

#include <string.h>

#include "mbedtls/platform.h"

#include "lib/base/core/arena.h"

typedef struct block_t {
    size_t size;
    size_t taken;
} block_t;

_Static_assert(sizeof(block_t) == ES256_HEAP_ALIGN, "a block header keeps the memory behind it aligned");

static es256_heap_t *current_heap;

static block_t block_at(const es256_heap_t *heap, size_t place) {
    block_t block;
    memcpy(&block, heap->base + place, sizeof block);
    return block;
}

static void block_put(const es256_heap_t *heap, size_t place, block_t block) {
    memcpy(heap->base + place, &block, sizeof block);
}

static bool block_bytes(size_t count, size_t size, size_t *bytes) {
    size_t wanted;
    if (__builtin_mul_overflow(count, size, &wanted) ||
        __builtin_add_overflow(wanted, sizeof(block_t) + ES256_HEAP_ALIGN - 1, &wanted)) {
        return false;
    }
    *bytes = wanted / ES256_HEAP_ALIGN * ES256_HEAP_ALIGN;
    return true;
}

static size_t first_fit(const es256_heap_t *heap, size_t bytes) {
    size_t place = 0;
    while (place < heap->size) {
        block_t block = block_at(heap, place);
        if (block.taken == 0 && block.size >= bytes) {
            return place;
        }
        place += block.size;
    }
    return heap->size;
}

static void take_block(es256_heap_t *heap, size_t place, size_t bytes) {
    size_t rest = block_at(heap, place).size - bytes;
    if (rest > 0) {
        block_put(heap, place + bytes, (block_t){rest, 0});
    }
    block_put(heap, place, (block_t){bytes, 1});
    if (place + bytes > heap->reached) {
        heap->reached = place + bytes;
    }
}

static void *heap_calloc(size_t count, size_t size) {
    es256_heap_t *heap = current_heap;
    size_t bytes = 0;
    size_t place;
    if (heap == NULL) {
        return NULL;
    }
    place = block_bytes(count, size, &bytes) ? first_fit(heap, bytes) : heap->size;
    if (place == heap->size) {
        heap->refused = true;
        return NULL;
    }
    take_block(heap, place, bytes);
    return memset(heap->base + place + ES256_HEAP_ALIGN, 0, bytes - ES256_HEAP_ALIGN);
}

static void join_free_blocks(const es256_heap_t *heap) {
    size_t place = 0;
    while (place < heap->size) {
        block_t block = block_at(heap, place);
        size_t next = place + block.size;
        if (block.taken == 0 && next < heap->size && block_at(heap, next).taken == 0) {
            block_put(heap, place, (block_t){block.size + block_at(heap, next).size, 0});
        } else {
            place = next;
        }
    }
}

static void heap_free(void *payload) {
    const es256_heap_t *heap = current_heap;
    size_t place;
    if (payload == NULL || heap == NULL) {
        return;
    }
    place = (size_t)((uint8_t *)payload - heap->base) - ES256_HEAP_ALIGN;
    block_put(heap, place, (block_t){block_at(heap, place).size, 0});
    join_free_blocks(heap);
}

bool es256_heap_enter(es256_heap_t *heap, void *work, size_t work_size) {
    core_arena_t whole;
    memset(heap, 0, sizeof *heap);
    if (core_arena_init(&whole, work, work_size)) {
        heap->base = core_arena_alloc(&whole, ES256_HEAP_ALIGN, ES256_HEAP_ALIGN);
    }
    if (heap->base != NULL) {
        heap->skew = core_arena_used(&whole) - ES256_HEAP_ALIGN;
        heap->size = (work_size - heap->skew) / ES256_HEAP_ALIGN * ES256_HEAP_ALIGN;
        block_put(heap, 0, (block_t){heap->size, 0});
    }
    if (mbedtls_platform_set_calloc_free(heap_calloc, heap_free) != 0) {
        return false;
    }
    current_heap = heap;
    return true;
}

void es256_heap_leave(void) {
    current_heap = NULL;
}

size_t es256_heap_used(const es256_heap_t *heap) {
    return heap->skew + heap->reached;
}
