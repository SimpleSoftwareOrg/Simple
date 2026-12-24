#include "lib/ds/textpool/textpool.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/textpool/src/textpool_internal.h"
#include "lib/fmt/sha256/sha256.h"

enum { SPARE_PART = 8 };

void textpool_init(textpool *pool, const textpool_memory *memory) {
    *pool = (textpool){.memory = *memory};
    for (uint32_t index = 0; index < memory->row_count; index++) {
        memory->rows[index] = (textpool_row){0};
        textpool_append(pool, TEXTPOOL_FREE, index + 1u);
    }
}

static bool is_digest_of(const uint8_t digest[TEXTPOOL_DIGEST_BYTES], textpool_text text) {
    uint8_t real[SHA256_BYTES];
    return sha256_of(text.bytes, text.count, real) && memcmp(real, digest, sizeof real) == 0;
}

static uint32_t next_to_go(const textpool *pool) {
    return pool->ends[TEXTPOOL_UNUSED].after;
}

static bool has_free_row(const textpool *pool) {
    return pool->ends[TEXTPOOL_FREE].after != 0;
}

static void let_go(textpool *pool, uint32_t link) {
    pool->stored_bytes -= textpool_row_at(pool, link)->length;
    textpool_forget(pool, link);
    textpool_take(pool, TEXTPOOL_PLACED, link);
    textpool_take(pool, TEXTPOOL_UNUSED, link);
    textpool_append(pool, TEXTPOOL_FREE, link);
}

static void close_gaps(textpool *pool) {
    uint32_t end = 0;
    uint32_t link = pool->ends[TEXTPOOL_PLACED].after;
    while (link != 0) {
        textpool_row *row = textpool_row_at(pool, link);
        if (row->place != end) memmove(pool->memory.bytes + end, pool->memory.bytes + row->place, row->length);
        row->place = end;
        end += row->length;
        link = row->links[TEXTPOOL_PLACED].after;
    }
    pool->end = end;
}

static void make_room(textpool *pool, uint32_t count) {
    uint64_t wanted = UINT64_C(0) + count + pool->memory.byte_count / SPARE_PART;
    while (next_to_go(pool) != 0 && pool->memory.byte_count - pool->stored_bytes < wanted) let_go(pool, next_to_go(pool));
    close_gaps(pool);
}

static bool can_hold(const textpool *pool, uint32_t count) {
    return count <= pool->memory.byte_count - pool->used_bytes && (has_free_row(pool) || next_to_go(pool) != 0);
}

static void store(textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES], textpool_text text) {
    uint32_t link = pool->ends[TEXTPOOL_FREE].after;
    textpool_row *row = textpool_row_at(pool, link);
    textpool_take(pool, TEXTPOOL_FREE, link);
    textpool_append(pool, TEXTPOOL_PLACED, link);
    memcpy(row->digest, digest, sizeof row->digest);
    row->place = pool->end;
    row->length = text.count;
    row->uses = 1;
    textpool_enter(pool, link);
    if (text.count != 0) memcpy(pool->memory.bytes + pool->end, text.bytes, text.count);
    pool->end += text.count;
    pool->stored_bytes += text.count;
    pool->used_bytes += text.count;
}

static bool add_use(textpool *pool, uint32_t link) {
    textpool_row *row = textpool_row_at(pool, link);
    if (row->uses == UINT32_MAX) return false;
    if (row->uses == 0) {
        textpool_take(pool, TEXTPOOL_UNUSED, link);
        pool->used_bytes += row->length;
    }
    row->uses++;
    return true;
}

textpool_rc textpool_put(textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES], textpool_text text) {
    uint32_t link;
    if (text.count > pool->memory.longest) return TEXTPOOL_TOO_LONG;
    if (!is_digest_of(digest, text)) return TEXTPOOL_WRONG_DIGEST;
    link = textpool_find(pool, digest);
    if (link != 0) return add_use(pool, link) ? TEXTPOOL_SHARED : TEXTPOOL_FULL;
    if (!can_hold(pool, text.count)) return TEXTPOOL_FULL;
    if (!has_free_row(pool)) let_go(pool, next_to_go(pool));
    if (text.count > pool->memory.byte_count - pool->end) make_room(pool, text.count);
    store(pool, digest, text);
    return TEXTPOOL_STORED;
}

bool textpool_use(textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES]) {
    uint32_t link = textpool_find(pool, digest);
    return link != 0 && add_use(pool, link);
}

bool textpool_drop(textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES]) {
    uint32_t link = textpool_find(pool, digest);
    textpool_row *row = link == 0 ? NULL : textpool_row_at(pool, link);
    if (row == NULL || row->uses == 0) return false;
    row->uses--;
    if (row->uses == 0) {
        textpool_append(pool, TEXTPOOL_UNUSED, link);
        pool->used_bytes -= row->length;
    }
    return true;
}

bool textpool_get(const textpool *pool, const uint8_t digest[TEXTPOOL_DIGEST_BYTES], textpool_text *view) {
    uint32_t link = textpool_find(pool, digest);
    const textpool_row *row = link == 0 ? NULL : textpool_row_at(pool, link);
    if (row == NULL) return false;
    *view = (textpool_text){.bytes = pool->memory.bytes + row->place, .count = row->length};
    return true;
}
