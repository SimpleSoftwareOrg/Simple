/* tls_stream/src/heap.c: the arena allocator handed to mbedTLS (no malloc), and the slot that says which object
 * is connected. mbedtls_platform_set_calloc_free() takes plain functions, so the active object is a global.
 * The free blocks form a list by address: a request takes the first that is large enough and never looks at a taken
 * block, and a block given back joins its free neighbours at once. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "mbedtls/platform.h"

#include "lib/io/tls_stream/src/internal.h"

enum { ALIGN = 16, BLOCK_MIN = 32, FREE = 5, TAKEN = 10 };

typedef struct block_t {
    size_t marked; /* the size of the whole block, header included; a multiple of ALIGN, plus FREE or TAKEN */
    size_t before; /* the size of the block in front of it, 0 for the first */
} block_t;

/* What stands in the payload of a free block: its neighbours in the list of free blocks, by address. */
typedef struct hole_t {
    unsigned char *next;
    unsigned char *prev;
} hole_t;

_Static_assert(sizeof(block_t) == ALIGN, "the block header keeps payloads aligned");
_Static_assert(sizeof(block_t) + sizeof(hole_t) <= BLOCK_MIN, "the smallest block holds its links");

static tls_obj_t *g_active;

static block_t block_at(const unsigned char *at)
{
    block_t block;
    memcpy(&block, at, sizeof block);
    return block;
}

static size_t block_size(const unsigned char *at)
{
    return block_at(at).marked / ALIGN * ALIGN;
}

static bool block_has(const unsigned char *at, size_t mark)
{
    return block_at(at).marked % ALIGN == mark;
}

static unsigned char *block_after(const tls_heap_t *h, unsigned char *at)
{
    unsigned char *next = at + block_size(at);
    return next < h->base + h->size ? next : NULL;
}

/* The block behind it learns the new size too. */
static void block_put(const tls_heap_t *h, unsigned char *at, block_t block)
{
    unsigned char *next;
    memcpy(at, &block, sizeof block);
    next = block_after(h, at);
    if (next != NULL) {
        block_t behind = block_at(next);
        behind.before = block_size(at);
        memcpy(next, &behind, sizeof behind);
    }
}

static hole_t hole_at(const unsigned char *at)
{
    hole_t hole;
    memcpy(&hole, at + ALIGN, sizeof hole);
    return hole;
}

static void hole_next_set(tls_heap_t *h, unsigned char *at, unsigned char *next)
{
    if (at == NULL) {
        h->holes = next;
        return;
    }
    memcpy(at + ALIGN + offsetof(hole_t, next), &next, sizeof next);
}

static void hole_prev_set(unsigned char *at, unsigned char *prev)
{
    if (at != NULL) {
        memcpy(at + ALIGN + offsetof(hole_t, prev), &prev, sizeof prev);
    }
}

static void hole_link(tls_heap_t *h, unsigned char *at, hole_t between)
{
    memcpy(at + ALIGN, &between, sizeof between);
    hole_next_set(h, between.prev, at);
    hole_prev_set(between.next, at);
}

static void hole_unlink(tls_heap_t *h, const unsigned char *at)
{
    hole_t hole = hole_at(at);
    hole_next_set(h, hole.prev, hole.next);
    hole_prev_set(hole.next, hole.prev);
}

static void hole_insert(tls_heap_t *h, unsigned char *at)
{
    hole_t between = {h->holes, NULL};
    while (between.next != NULL && between.next < at) {
        between.prev = between.next;
        between.next = hole_at(between.next).next;
    }
    hole_link(h, at, between);
}

void tls_heap_setup(tls_heap_t *h, void *mem, size_t size)
{
    unsigned char *room = mem;
    size_t skew;
    h->base = __builtin_align_up(room, ALIGN);
    skew = (size_t) (h->base - room);
    h->size = (size - skew) / ALIGN * ALIGN;
    h->used = 0;
    h->peak = 0;
    h->failed = false;
    h->broken = false;
    block_put(h, h->base, (block_t){h->size | FREE, 0});
    hole_link(h, h->base, (hole_t){NULL, NULL});
}

/* The first hole by address that is large enough. */
static unsigned char *find_fit(const tls_heap_t *h, size_t need)
{
    unsigned char *at = h->holes;
    while (at != NULL && block_size(at) < need) {
        at = hole_at(at).next;
    }
    return at;
}

/* Turns the hole into a taken block; what is left over stays a hole when it can hold one. Returns the size taken. */
static size_t take(tls_heap_t *h, unsigned char *at, size_t need)
{
    hole_t hole = hole_at(at);
    size_t before = block_at(at).before;
    size_t rest = block_size(at) - need;
    hole_unlink(h, at);
    if (rest < BLOCK_MIN) {
        block_put(h, at, (block_t){(need + rest) | TAKEN, before});
        return need + rest;
    }
    block_put(h, at + need, (block_t){rest | FREE, need});
    hole_link(h, at + need, hole);
    block_put(h, at, (block_t){need | TAKEN, before});
    return need;
}

/* *need = the payload rounded up to ALIGN, plus the header; both steps refuse a size_t overflow */
static bool block_need(size_t count, size_t size, size_t *need)
{
    if (__builtin_mul_overflow(count, size, need) || __builtin_add_overflow(*need, sizeof(block_t) + ALIGN - 1U, need)) {
        return false;
    }
    *need = *need / ALIGN * ALIGN;
    *need = *need < BLOCK_MIN ? BLOCK_MIN : *need;
    return true;
}

static void *heap_calloc(size_t count, size_t size)
{
    tls_heap_t *h;
    unsigned char *at;
    size_t need = 0;
    if (g_active == NULL) {
        return NULL;
    }
    h = &g_active->heap;
    at = !h->broken && block_need(count, size, &need) ? find_fit(h, need) : NULL;
    if (at == NULL) {
        h->failed = true;
        return NULL;
    }
    need = take(h, at, need);
    h->used += need;
    h->peak = h->used > h->peak ? h->used : h->peak;
    memset(at + ALIGN, 0, need - ALIGN);
    return at + ALIGN;
}

/* The block of a payload that heap_calloc() gave out and that was not given back since, or NULL. */
static unsigned char *taken_block(const tls_heap_t *h, const void *p)
{
    const unsigned char *payload = p;
    size_t offset;
    unsigned char *at;
    unsigned char *next;
    if (payload < h->base + ALIGN || payload >= h->base + h->size) {
        return NULL;
    }
    offset = (size_t) (payload - h->base);
    if (offset % ALIGN != 0U) {
        return NULL;
    }
    at = h->base + (offset - ALIGN);
    if (!block_has(at, TAKEN) || block_size(at) < BLOCK_MIN || block_size(at) > h->size - (offset - ALIGN)) {
        return NULL;
    }
    next = block_after(h, at);
    return next == NULL || block_at(next).before == block_size(at) ? at : NULL;
}

/* The block and the one behind it become one; nothing of the second header and its links stays. */
static void join(const tls_heap_t *h, unsigned char *at, unsigned char *next)
{
    size_t size = block_size(at) + block_size(next);
    memset(next, 0, BLOCK_MIN);
    block_put(h, at, (block_t){size | FREE, block_at(at).before});
}

/* Wipes the payload and joins the block to the free ones beside it. */
static void give_back(tls_heap_t *h, unsigned char *at)
{
    size_t size = block_size(at);
    size_t before = block_at(at).before;
    unsigned char *next = block_after(h, at);
    memset(at + ALIGN, 0, size - ALIGN);
    block_put(h, at, (block_t){size | FREE, before});
    if (next != NULL && block_has(next, FREE)) {
        hole_unlink(h, next);
        join(h, at, next);
    }
    if (before != 0U && block_has(at - before, FREE)) {
        join(h, at - before, at);
    } else {
        hole_insert(h, at);
    }
}

static void heap_free(void *p)
{
    tls_heap_t *h;
    unsigned char *at;
    if (p == NULL || g_active == NULL) {
        return;
    }
    h = &g_active->heap;
    at = taken_block(h, p);
    if (at == NULL) {
        h->broken = true;
        return;
    }
    h->used -= block_size(at);
    give_back(h, at);
}

bool tls_claim(tls_obj_t *o)
{
    if (g_active != NULL) {
        return false;
    }
    /* always 0 in mbedtls 3.6.7 (platform.c): the hook cannot fail to install */
    (void) mbedtls_platform_set_calloc_free(heap_calloc, heap_free);
    g_active = o;
    return true;
}

void tls_release(tls_obj_t *o)
{
    if (g_active == o) {
        g_active = NULL;
    }
}

const tls_obj_t *tls_active(void)
{
    return g_active;
}
