#include <string.h>

#include "systems/factory_work/run/disk_book/src/disk_book_internal.h"

enum { DISK_BOOK_LIMIT_TIMES = 2 };

typedef struct disk_book_cand {
    uint64_t age_us;
    uint32_t row_idx;
    uint8_t never;
    uint8_t valid;
    uint8_t reserved[2];
} disk_book_cand;

typedef struct disk_book_turns {
    disk_book_cand last[2];
    uint8_t side;
    uint8_t reserved[7];
} disk_book_turns;

static uint64_t disk_book_interval_us(const disk_book_row *row) {
    uint64_t diff;
    uint64_t larger;
    if (row->root <= DISK_BOOK_HOT_ROOT_MAX) {
        return DISK_BOOK_HOUR_US;
    }
    diff = disk_book_abs_diff(row->bytes, row->base_bytes);
    larger = row->bytes >= row->base_bytes ? row->bytes : row->base_bytes;
    if (disk_book_at_least_5pct(diff, larger)) {
        return DISK_BOOK_SIX_HOURS_US;
    }
    return DISK_BOOK_DAY_US;
}

static bool disk_book_row_reachable(const disk_book *book, const disk_book_row *row) {
    const disk_book_root *root;
    if (!row->used || row->root >= DISK_BOOK_ROOTS) {
        return false;
    }
    root = &book->roots[row->root];
    return disk_book_root_active(root) && root->state != RUN_DISK_STATE_UNREADABLE;
}

static bool disk_book_row_due(const disk_book *book, uint32_t row_idx, int64_t now_us, disk_book_cand *cand) {
    const disk_book_row *row = &book->rows[row_idx];
    bool never = row->read_us == 0;
    uint64_t age = never ? 0u : disk_book_age_us(now_us, row->read_us);
    if (!disk_book_row_reachable(book, row)) {
        return false;
    }
    if (!never && age < disk_book_interval_us(row)) {
        return false;
    }
    *cand = (disk_book_cand){.age_us = age, .row_idx = row_idx, .never = never ? 1u : 0u, .valid = 1u};
    return true;
}

uint32_t disk_book_limit_s(uint32_t took_ms) {
    uint32_t min_ms = DISK_BOOK_LIMIT_MIN_S * DISK_BOOK_MS_PER_S;
    uint32_t max_ms = DISK_BOOK_LIMIT_MAX_S * DISK_BOOK_MS_PER_S;
    if (took_ms < min_ms / DISK_BOOK_LIMIT_TIMES) {
        return DISK_BOOK_LIMIT_MIN_S;
    }
    if (took_ms > max_ms / DISK_BOOK_LIMIT_TIMES) {
        return DISK_BOOK_LIMIT_MAX_S;
    }
    return (took_ms * DISK_BOOK_LIMIT_TIMES) / DISK_BOOK_MS_PER_S;
}

static bool disk_book_cand_better(const disk_book_cand *left, const disk_book_cand *right) {
    if (left->never == 0u && left->age_us != right->age_us) {
        return left->age_us > right->age_us;
    }
    return left->row_idx < right->row_idx;
}

static bool disk_book_pick_next(const disk_book *book, int64_t now_us, const disk_book_cand *prev, disk_book_cand *best) {
    uint32_t idx;
    best->valid = 0u;
    for (idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        disk_book_cand cur = {0};
        if (!disk_book_row_due(book, idx, now_us, &cur) || cur.never != prev->never) {
            continue;
        }
        if (prev->valid != 0u && !disk_book_cand_better(prev, &cur)) {
            continue;
        }
        if (best->valid == 0u || disk_book_cand_better(&cur, best)) {
            *best = cur;
        }
    }
    return best->valid != 0u;
}

static bool disk_book_pick_turn(const disk_book *book, int64_t now_us, disk_book_turns *turns, disk_book_cand *best) {
    for (uint32_t tried = 0u; tried < sizeof turns->last / sizeof turns->last[0]; tried++) {
        disk_book_cand *last = &turns->last[turns->side];
        turns->side = turns->side == 0u ? 1u : 0u;
        if (disk_book_pick_next(book, now_us, last, best)) {
            *last = *best;
            return true;
        }
    }
    return false;
}

static uint32_t disk_book_count_due(const disk_book *book, int64_t now_us) {
    uint32_t idx;
    uint32_t total = 0u;
    for (idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        disk_book_cand cur = {0};
        if (disk_book_row_due(book, idx, now_us, &cur)) {
            total++;
        }
    }
    return total;
}

static void disk_book_write_due(const disk_book_row *row, disk_book_due_item *item) {
    item->number = row->number;
    item->limit_s = disk_book_limit_s(row->took_ms);
    item->root = row->root;
    memset(item->reserved, 0, sizeof item->reserved);
}

uint32_t disk_book_due(const disk_book *book, int64_t now_us, disk_book_due_item *out, uint32_t cap) {
    uint32_t keep = cap < DISK_BOOK_DUE_MAX ? cap : DISK_BOOK_DUE_MAX;
    uint32_t slot;
    disk_book_turns turns = {.last = {{.never = 1u}}};
    if (book == NULL) {
        return 0u;
    }
    for (slot = 0u; out != NULL && slot < keep; slot++) {
        disk_book_cand best = {0};
        if (!disk_book_pick_turn(book, now_us, &turns, &best)) {
            break;
        }
        disk_book_write_due(&book->rows[best.row_idx], &out[slot]);
    }
    return disk_book_count_due(book, now_us);
}

uint64_t disk_book_growth(const disk_book_row *row) {
    uint64_t elapsed;
    if (row == NULL || !row->used || row->read_us == 0) {
        return 0u;
    }
    if (disk_book_is_least(row->state) || disk_book_is_least(row->base_state)) {
        return 0u;
    }
    if (row->bytes <= row->base_bytes) {
        return 0u;
    }
    elapsed = disk_book_age_us(row->read_us, row->base_us);
    if (elapsed < DISK_BOOK_HOUR_US) {
        return 0u;
    }
    return disk_book_mul_div(row->bytes - row->base_bytes, DISK_BOOK_HOUR_US, elapsed, 1u);
}
