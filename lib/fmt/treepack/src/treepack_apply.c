#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/treepack/src/treepack_internal.h"

typedef struct treepack_build {
    treerows_base old;
    treerows_base made;
    const treepack_room *room;
    uint32_t place;
} treepack_build;

static core_str_t path_of(const treerows_base *base, uint32_t place) {
    const treerows_row *row = &base->rows[place];
    return (core_str_t){base->paths + row->path_at, row->path_length};
}

static bool keep(treepack_build *build, core_str_t path, const treerows_row *row) {
    treerows_row *kept;
    if (build->made.count == build->room->row_room || path.len > build->room->path_room - build->made.path_bytes) {
        return false;
    }
    kept = &build->room->rows[build->made.count];
    *kept = *row;
    kept->path_at = build->made.path_bytes;
    if (!core_narrow_u8(path.len, &kept->path_length)) return false;
    memcpy(build->room->paths + kept->path_at, path.ptr, path.len);
    build->made.path_bytes += kept->path_length;
    build->made.count++;
    return true;
}

static bool keep_old_before(treepack_build *build, core_str_t path) {
    while (build->place < build->old.count && treepack_before(path_of(&build->old, build->place), path)) {
        if (!keep(build, path_of(&build->old, build->place), &build->old.rows[build->place])) return false;
        build->place++;
    }
    return true;
}

static bool keep_rest(treepack_build *build) {
    while (build->place < build->old.count) {
        if (!keep(build, path_of(&build->old, build->place), &build->old.rows[build->place])) return false;
        build->place++;
    }
    return true;
}

static treepack_fault merge_row(treepack_build *build, const treepack_walk *walk) {
    core_str_t path = {walk->last, walk->length};
    const treerows_row *old = NULL;
    if (!keep_old_before(build, path)) return TREEPACK_NO_ROOM;
    if (build->place < build->old.count && core_str_eq(path_of(&build->old, build->place), path)) {
        old = &build->old.rows[build->place];
        build->place++;
    }
    if (walk->row.mode == TREEROWS_GONE) return old == NULL ? TREEPACK_BAD_ROW : TREEPACK_FINE;
    if (treepack_same(old, &walk->row)) return TREEPACK_BAD_ROW;
    return keep(build, path, &walk->row) ? TREEPACK_FINE : TREEPACK_NO_ROOM;
}

static bool base_matches(const treerows_base *base, const uint8_t wanted[TREEROWS_DIGEST_BYTES]) {
    uint8_t digest[TREEROWS_DIGEST_BYTES];
    treerows_view view;
    if (base == NULL) return false;
    view = (treerows_view){*base, NULL};
    return treerows_digest(&view, digest) && memcmp(digest, wanted, sizeof digest) == 0;
}

static treepack_fault apply_rows(treepack_walk *walk, treepack_build *build) {
    while (true) {
        treepack_fault fault = treepack_next(walk);
        if (fault != TREEPACK_FINE) return fault;
        if (walk->ended) break;
        fault = merge_row(build, walk);
        if (fault != TREEPACK_FINE) return fault;
    }
    if (walk->rest.len != 0) return TREEPACK_BYTES_AFTER_END;
    return keep_rest(build) ? TREEPACK_FINE : TREEPACK_NO_ROOM;
}

static bool result_matches(const treerows_base *made, const uint8_t wanted[TREEROWS_DIGEST_BYTES]) {
    uint8_t digest[TREEROWS_DIGEST_BYTES];
    treerows_view view = {*made, NULL};
    return treerows_digest(&view, digest) && memcmp(digest, wanted, sizeof digest) == 0;
}

static treepack_fault finish_apply(treepack_walk *walk, treepack_build *build, const treepack_head *head) {
    treepack_fault fault = apply_rows(walk, build);
    if (fault != TREEPACK_FINE) return fault;
    if (!treerows_base_sound(&build->made)) return TREEPACK_NOT_SOUND;
    if (!result_matches(&build->made, head->result)) return TREEPACK_OTHER_RESULT;
    return TREEPACK_FINE;
}

treepack_fault treepack_apply(core_str_t bytes, const treerows_base *base, treepack_room *room,
                              treerows_base *result) {
    treepack_head head;
    treepack_walk walk = {0};
    treepack_build build = {.made = {room->rows, room->paths, 0, 0}, .room = room};
    treepack_fault fault;
    memset(result, 0, sizeof *result);
    fault = treepack_head_read(bytes, &head);
    if (fault != TREEPACK_FINE) return fault;
    if (head.form == TREEPACK_DIFFERENCE) {
        if (!base_matches(base, head.base)) return TREEPACK_OTHER_BASE;
        build.old = *base;
    }
    walk.rest = (core_str_t){bytes.ptr + TREEPACK_HEAD_BYTES, bytes.len - TREEPACK_HEAD_BYTES};
    walk.last = room->path;
    fault = finish_apply(&walk, &build, &head);
    if (fault != TREEPACK_FINE) return fault;
    *result = build.made;
    return TREEPACK_FINE;
}
