#include <string.h>

#include "systems/factory_work/run/disk_book/src/disk_book_internal.h"

bool disk_book_is_least(uint8_t state) {
    return state == RUN_DISK_STATE_TIME || state == RUN_DISK_STATE_UNREADABLE || state == RUN_DISK_STATE_DEPTH;
}

bool disk_book_root_active(const disk_book_root *root) {
    return root != NULL && root->path_bytes > 0u && root->state != RUN_DISK_STATE_GONE;
}

uint64_t disk_book_age_us(int64_t now_us, int64_t then_us) {
    if (now_us <= then_us) {
        return 0u;
    }
    return (uint64_t)now_us - (uint64_t)then_us;
}

uint64_t disk_book_abs_diff(uint64_t first, uint64_t second) {
    return first >= second ? first - second : second - first;
}

uint64_t disk_book_sat_add(uint64_t total, uint64_t more) {
    return more > UINT64_MAX - total ? UINT64_MAX : total + more;
}

bool disk_book_at_least_5pct(uint64_t diff, uint64_t larger) {
    if (larger == 0u) {
        return false;
    }
    return diff > (UINT64_MAX / DISK_BOOK_PCT_DIV) || diff * DISK_BOOK_PCT_DIV >= larger;
}

static bool disk_book_meta_differs(const disk_book_row *row, const run_disk_size *next) {
    return next->label != row->label || next->reason != row->reason || next->run_id != row->run_id;
}

static bool disk_book_big_move(const disk_book_row *row, const run_disk_size *next) {
    uint64_t moved = disk_book_abs_diff(next->bytes, row->bytes);
    uint64_t larger = next->bytes >= row->bytes ? next->bytes : row->bytes;
    return moved >= DISK_BOOK_NEWS_BYTES && disk_book_at_least_5pct(moved, larger);
}

static bool disk_book_row_ready(const disk_book_row *row, const run_disk_size *next) {
    return row != NULL && row->used != 0u && row->read_us != 0 && row->root == next->root;
}

static bool disk_book_state_news(const disk_book_row *row, const run_disk_size *next) {
    if (next->state == row->state) {
        return false;
    }
    return !(disk_book_is_least(next->state) && disk_book_is_least(row->state));
}

bool disk_book_news(const disk_book_row *row, const run_disk_size *next) {
    bool shrunk_least;
    if (next == NULL) {
        return false;
    }
    if (!disk_book_row_ready(row, next) || disk_book_meta_differs(row, next)) {
        return true;
    }
    if (disk_book_state_news(row, next)) {
        return true;
    }
    shrunk_least = disk_book_is_least(next->state) && next->bytes < row->bytes;
    return disk_book_big_move(row, next) && !shrunk_least;
}

uint8_t disk_book_changed(const disk_book_row *row, uint64_t bytes, int64_t newest_us) {
    if (row == NULL || !row->used || row->read_us == 0) {
        return 1u;
    }
    if (row->bytes != bytes || row->newest_us != newest_us) {
        return 1u;
    }
    return 0u;
}

bool disk_book_free_news(const disk_book_root *root, const run_disk_free *next, core_str_t path) {
    if (next == NULL) {
        return false;
    }
    if (!disk_book_root_active(root)) {
        return true;
    }
    if (path.len != root->path_bytes || (path.len > 0u && path.ptr == NULL)) {
        return true;
    }
    if (path.len > 0u && memcmp(root->path, path.ptr, path.len) != 0) {
        return true;
    }
    if (next->state != root->state || next->level != root->level) {
        return true;
    }
    return disk_book_abs_diff(next->free, root->free) >= DISK_BOOK_FREE_MOVE_BYTES;
}
