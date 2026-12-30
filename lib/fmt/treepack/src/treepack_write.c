#include <string.h>

#include "lib/fmt/treepack/src/treepack_internal.h"

typedef struct treepack_pair {
    treerows_entry old;
    treerows_entry now;
} treepack_pair;

bool treepack_before(core_str_t left, core_str_t right) {
    size_t limit = left.len < right.len ? left.len : right.len;
    int order = limit == 0 ? 0 : memcmp(left.ptr, right.ptr, limit);
    return order != 0 ? order < 0 : left.len < right.len;
}

bool treepack_same(const treerows_row *left, const treerows_row *right) {
    if (left == NULL || right == NULL) return left == right;
    return left->mode == right->mode && left->size == right->size &&
           memcmp(left->content, right->content, TREEROWS_DIGEST_BYTES) == 0;
}

static void put_byte(core_buf_t *into, size_t value) {
    uint8_t byte;
    if (value > UINT8_MAX) return;
    byte = value & UINT8_MAX;
    core_buf_put(into, &byte, 1);
}

static void put_size(core_buf_t *into, uint64_t size) {
    for (uint32_t index = 0; index < TREEPACK_SIZE_BYTES; index++) {
        put_byte(into, (size >> (index * TREEPACK_BYTE_BITS)) & UINT8_MAX);
    }
}

static size_t shared_length(core_str_t before, core_str_t path) {
    size_t limit = before.len < path.len ? before.len : path.len;
    size_t shared = 0;
    while (shared < limit && before.ptr[shared] == path.ptr[shared]) shared++;
    return shared;
}

static void put_row(core_buf_t *into, core_str_t before, core_str_t path, const treerows_row *row) {
    size_t shared = shared_length(before, path);
    uint8_t mode = row == NULL ? TREEROWS_GONE : row->mode;
    put_byte(into, mode);
    put_byte(into, shared);
    put_byte(into, path.len - shared);
    core_buf_put(into, path.ptr + shared, path.len - shared);
    if (row == NULL) return;
    put_size(into, row->size);
    core_buf_put(into, row->content, TREEROWS_DIGEST_BYTES);
}

static bool entry_after(const treerows_view *view, core_str_t last, treerows_cursor *cursor, treerows_entry *entry) {
    if (last.len != 0) memcpy(cursor->last, last.ptr, last.len);
    cursor->length = last.len;
    return treerows_next(view, cursor, entry);
}

typedef struct treepack_sources {
    const treerows_view *base;
    const treerows_view *tree;
    treerows_cursor cursor;
} treepack_sources;

static bool pair_after(treepack_sources *sources, core_str_t last, treepack_pair *pair) {
    bool had = entry_after(sources->base, last, &sources->cursor, &pair->old);
    bool has = entry_after(sources->tree, last, &sources->cursor, &pair->now);
    if (!had && !has) return false;
    if (!has || (had && treepack_before(pair->old.name, pair->now.name))) {
        pair->now = (treerows_entry){pair->old.name, NULL};
    } else if (!had || treepack_before(pair->now.name, pair->old.name)) {
        pair->old = (treerows_entry){pair->now.name, NULL};
    }
    return true;
}

static void put_rows(core_buf_t *into, const treerows_view *base, const treerows_view *tree) {
    treepack_sources sources = {.base = base, .tree = tree};
    treepack_pair pair;
    core_str_t last = {0};
    core_str_t before = {0};
    while (pair_after(&sources, last, &pair)) {
        last = pair.now.name;
        if (treepack_same(pair.old.row, pair.now.row)) continue;
        put_row(into, before, last, pair.now.row);
        before = last;
    }
}

static void put_head(core_buf_t *into, treepack_form form, const uint8_t result[TREEROWS_DIGEST_BYTES],
                     const uint8_t base_digest[TREEROWS_DIGEST_BYTES]) {
    core_buf_put(into, treepack_mark, sizeof treepack_mark);
    put_byte(into, form);
    core_buf_put(into, result, TREEROWS_DIGEST_BYTES);
    core_buf_put(into, base_digest, TREEROWS_DIGEST_BYTES);
}

static treepack_fault write_form(core_buf_t *into, const treerows_view *base, const treerows_view *tree,
                                 treepack_form form) {
    static const uint8_t end_bytes[TREEPACK_END_BYTES] = {0};
    uint8_t result[TREEROWS_DIGEST_BYTES] = {0};
    uint8_t base_digest[TREEROWS_DIGEST_BYTES] = {0};
    size_t start;
    if (!treerows_view_sound(base) || !treerows_view_sound(tree)) return TREEPACK_NOT_SOUND;
    if (!treerows_digest(tree, result)) return TREEPACK_NO_HASH;
    if (form == TREEPACK_DIFFERENCE && !treerows_digest(base, base_digest)) return TREEPACK_NO_HASH;
    start = core_buf_len(into);
    put_head(into, form, result, base_digest);
    put_rows(into, base, tree);
    core_buf_put(into, end_bytes, sizeof end_bytes);
    if (!core_buf_overflow(into)) return TREEPACK_FINE;
    core_buf_truncate(into, start);
    return TREEPACK_NO_ROOM;
}

treepack_fault treepack_write_whole(core_buf_t *into, const treerows_view *tree) {
    treerows_view empty = {.overlay = NULL};
    return write_form(into, &empty, tree, TREEPACK_WHOLE);
}

treepack_fault treepack_write_difference(core_buf_t *into, const treerows_view *base, const treerows_view *tree) {
    return write_form(into, base, tree, TREEPACK_DIFFERENCE);
}
