#include "lib/io/es256/src/es256_heap.h"

#include <string.h>

#include "mbedtls/platform.h"

#include "lib/base/core/arena.h"

typedef struct block_t {
    size_t size;
    size_t taken;
} block_t;

typedef struct es256_heap_t {
    uint8_t *base;
    size_t size;
    size_t skew;
    size_t reached;
    bool refused;
    bool active;
    _Alignas(ES256_HEAP_ALIGN) uint8_t key_work[ES256_KEY_WORK_BYTES];
} es256_heap_t;

_Static_assert(sizeof(block_t) == ES256_HEAP_ALIGN, "a block header keeps the memory behind it aligned");

static es256_heap_t current_heap;

static block_t block_at(size_t place) {
    block_t block;
    memcpy(&block, current_heap.base + place, sizeof block);
    return block;
}

static void block_put(size_t place, block_t block) {
    memcpy(current_heap.base + place, &block, sizeof block);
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

static size_t first_fit(size_t bytes) {
    size_t place = 0;
    while (place < current_heap.size) {
        block_t block = block_at(place);
        if (block.taken == 0 && block.size >= bytes) {
            return place;
        }
        place += block.size;
    }
    return current_heap.size;
}

static void take_block(size_t place, size_t bytes) {
    size_t rest = block_at(place).size - bytes;
    if (rest > 0) {
        block_put(place + bytes, (block_t){rest, 0});
    }
    block_put(place, (block_t){bytes, 1});
    if (place + bytes > current_heap.reached) {
        current_heap.reached = place + bytes;
    }
}

static void *heap_calloc(size_t count, size_t size) {
    size_t bytes = 0;
    size_t place;
    if (!current_heap.active) {
        return NULL;
    }
    place = block_bytes(count, size, &bytes) ? first_fit(bytes) : current_heap.size;
    if (place == current_heap.size) {
        current_heap.refused = true;
        return NULL;
    }
    take_block(place, bytes);
    return memset(current_heap.base + place + ES256_HEAP_ALIGN, 0, bytes - ES256_HEAP_ALIGN);
}

static void join_free_blocks(void) {
    size_t place = 0;
    while (place < current_heap.size) {
        block_t block = block_at(place);
        size_t next = place + block.size;
        if (block.taken == 0 && next < current_heap.size && block_at(next).taken == 0) {
            block_put(place, (block_t){block.size + block_at(next).size, 0});
        } else {
            place = next;
        }
    }
}

static void heap_free(void *payload) {
    size_t place;
    if (payload == NULL || !current_heap.active) {
        return;
    }
    place = (size_t)((uint8_t *)payload - current_heap.base) - ES256_HEAP_ALIGN;
    block_put(place, (block_t){block_at(place).size, 0});
    join_free_blocks();
}

static void reset_header(void) {
    current_heap.base = NULL;
    current_heap.size = 0;
    current_heap.skew = 0;
    current_heap.reached = 0;
    current_heap.refused = false;
    current_heap.active = false;
}

bool es256_heap_enter(void *work, size_t work_size) {
    core_arena_t whole;
    reset_header();
    if (core_arena_init(&whole, work, work_size)) {
        current_heap.base = core_arena_alloc(&whole, ES256_HEAP_ALIGN, ES256_HEAP_ALIGN);
    }
    if (current_heap.base != NULL) {
        current_heap.skew = core_arena_used(&whole) - ES256_HEAP_ALIGN;
        current_heap.size = (work_size - current_heap.skew) / ES256_HEAP_ALIGN * ES256_HEAP_ALIGN;
        block_put(0, (block_t){current_heap.size, 0});
    }
    if (mbedtls_platform_set_calloc_free(heap_calloc, heap_free) != 0) {
        return false;
    }
    current_heap.active = true;
    return true;
}

bool es256_heap_enter_key(void) {
    return es256_heap_enter(current_heap.key_work, sizeof current_heap.key_work);
}

void es256_heap_leave(void) {
    current_heap.active = false;
    current_heap.base = NULL;
    current_heap.size = 0;
}

bool es256_heap_refused(void) {
    return current_heap.refused;
}

size_t es256_heap_used(void) {
    return current_heap.skew + current_heap.reached;
}
