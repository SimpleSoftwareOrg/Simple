#include "lib/base/core/arena.h"

#include <stdint.h>

bool core_arena_init(core_arena_t *a, void *buf, size_t cap) {
    if (a == NULL) {
        return false;
    }
    if (buf == NULL && cap > 0) {
        return false;
    }
    *a = (core_arena_t){.base = (unsigned char *)buf, .cap = cap};
    return true;
}

void core_arena_start_sized(core_arena_t *arena, unsigned char *room, size_t cap) {
    if (arena != NULL && room != NULL) {
        *arena = (core_arena_t){.base = room, .cap = cap};
    }
}

static bool align_valid(size_t align) {
    if (align == 0 || align > CORE_ARENA_MAX_ALIGN) {
        return false;
    }
    return (align & (align - 1)) == 0;
}

static size_t pad_before(const unsigned char *place, size_t align, size_t room) {
    size_t pad = 0;
    if (room >= align) return (size_t)(__builtin_align_up(place, align) - place);
    while (pad < room && !__builtin_is_aligned(place + pad, align)) pad++;
    return pad;
}

void *core_arena_alloc(core_arena_t *a, size_t size, size_t align) {
    size_t remaining;
    size_t pad;
    unsigned char *block;

    if (a == NULL || a->cap == 0 || a->base == NULL || size == 0 || !align_valid(align)) {
        return NULL;
    }
    remaining = a->cap - a->used;
    pad = pad_before(a->base + a->used, align, remaining);
    if (size > remaining || pad > remaining - size) {
        return NULL;
    }
    block = a->base + a->used + pad;
    a->used += pad + size;
    return block;
}

size_t core_arena_used(const core_arena_t *a) {
    return a == NULL ? 0 : a->used;
}

size_t core_arena_capacity(const core_arena_t *a) {
    return a == NULL ? 0 : a->cap;
}

size_t core_arena_mark(const core_arena_t *a) {
    return core_arena_used(a);
}

bool core_arena_reset_to(core_arena_t *a, size_t mark) {
    if (a == NULL || mark > a->used) {
        return false;
    }
    a->used = mark;
    return true;
}

void core_arena_empty(core_arena_t *arena) {
    if (arena != NULL) arena->used = 0;
}
