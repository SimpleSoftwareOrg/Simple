#include "systems/factory_work/run/disk_look/disk_look.h"

#include "lib/base/core/bytes.h"
#include "lib/base/core/hex.h"

enum {
    DISK_LOOK_WHOLE_MIN_S = 60u,
    DISK_LOOK_WHOLE_TIMES = 4u,
    DISK_LOOK_MS_PER_S = 1000u
};

static const uint64_t DISK_LOOK_TEN_GIB = UINT64_C(10737418240);
static const uint64_t DISK_LOOK_HOUR_US = UINT64_C(3600000000);
static const uint64_t DISK_LOOK_DAY_US = UINT64_C(86400000000);

typedef struct disk_look_hurry_cand {
    uint64_t diff;
    uint64_t size;
    uint32_t row_idx;
    uint8_t valid;
    uint8_t reserved[3];
} disk_look_hurry_cand;

typedef struct disk_look_step {
    core_buf_t *into;
    uint32_t items;
    uint32_t sum_s;
    uint32_t urgent;
    uint32_t reserved;
} disk_look_step;

static uint64_t disk_look_abs_diff(uint64_t first, uint64_t second) {
    return first >= second ? first - second : second - first;
}

static uint32_t disk_look_limit_s(const disk_book_row *row) {
    uint64_t limit = disk_book_limit_s(row->took_ms);
    if (row->read_us != 0 && row->state == RUN_DISK_STATE_WHOLE) {
        limit = ((uint64_t)row->took_ms * DISK_LOOK_WHOLE_TIMES + DISK_LOOK_MS_PER_S - 1u) / DISK_LOOK_MS_PER_S;
        limit = limit < DISK_LOOK_WHOLE_MIN_S ? DISK_LOOK_WHOLE_MIN_S : limit;
    }
    return limit > DISK_LOOK_SUM_S ? DISK_LOOK_SUM_S : limit & UINT32_MAX;
}

static void disk_look_put_hex16(core_buf_t *into, uint64_t number) {
    unsigned char bytes[sizeof number];
    char signs[CORE_HEX_SIGNS_OF_BYTE * sizeof bytes];
    core_store_be64(bytes, number);
    core_hex_write(signs, bytes, sizeof bytes);
    for (size_t index = 0u; index < sizeof signs; index++) core_buf_put_char(into, signs[index]);
}

static void disk_look_put_row(disk_look_step *step, const disk_book_row *row) {
    uint32_t limit = disk_look_limit_s(row);
    if (step->items != 0u && step->sum_s + limit > DISK_LOOK_SUM_S) {
        return;
    }
    if (step->items != 0u) {
        core_buf_put_char(step->into, '.');
    }
    core_buf_put_u64(step->into, row->root);
    core_buf_put_char(step->into, '-');
    disk_look_put_hex16(step->into, row->number);
    core_buf_put_char(step->into, '-');
    core_buf_put_u64(step->into, limit);
    if (step->items < step->urgent) {
        core_buf_put_str(step->into, core_str_from_cstr("-now"));
    }
    step->sum_s += limit;
    step->items++;
}

static bool disk_look_overdue(int64_t now_us, int64_t last_read_us) {
    if (last_read_us <= 0 || now_us <= last_read_us) {
        return false;
    }
    return (uint64_t)now_us - (uint64_t)last_read_us >= DISK_LOOK_DAY_US;
}

static void disk_look_normal(const disk_look_ask *ask, core_buf_t *into, disk_look_plan *plan) {
    uint32_t total = disk_book_due(ask->book, ask->now_us, ask->room, DISK_LOOK_ITEMS);
    uint32_t listed = total < DISK_LOOK_ITEMS ? total : DISK_LOOK_ITEMS;
    disk_look_step step = {.into = into};
    step.urgent = disk_look_overdue(ask->now_us, ask->last_read_us) ? DISK_LOOK_HURRY_ITEMS : 0u;
    for (uint32_t idx = 0u; idx < listed; idx++) {
        const disk_book_row *row = disk_book_find(ask->book, ask->room[idx].number);
        if (row != NULL) {
            disk_look_put_row(&step, row);
        }
    }
    if (step.items == 0u) {
        core_buf_put_str(into, core_str_from_cstr("none"));
    }
    *plan = (disk_look_plan){.items = step.items, .waiting = total - step.items};
}

bool disk_look_fell(const disk_book_root *root, int64_t now_us) {
    uint64_t age_us;
    if (root == NULL || root->path_bytes == 0u || root->state != RUN_DISK_STATE_WHOLE) {
        return false;
    }
    if (root->mark_free == 0u || now_us < root->mark_us) {
        return false;
    }
    age_us = (uint64_t)now_us - (uint64_t)root->mark_us;
    if (age_us > DISK_LOOK_HOUR_US) {
        return false;
    }
    return root->free < root->mark_free && (root->mark_free - root->free) >= DISK_LOOK_TEN_GIB;
}

static bool disk_look_fallen(const disk_book *book, int64_t now_us, uint8_t *out_root) {
    uint8_t idx;
    uint64_t best_loss = 0u;
    bool found = false;
    for (idx = 0u; idx < DISK_BOOK_ROOTS; idx++) {
        const disk_book_root *root = &book->roots[idx];
        uint64_t loss;
        if (!disk_look_fell(root, now_us)) {
            continue;
        }
        loss = root->mark_free - root->free;
        if (!found || loss > best_loss) {
            best_loss = loss;
            *out_root = idx;
            found = true;
        }
    }
    return found;
}

static bool disk_look_hurry_row(const disk_book *book, uint32_t row_idx, uint8_t root, disk_look_hurry_cand *cand) {
    const disk_book_row *row = &book->rows[row_idx];
    if (row->used == 0u || row->root != root || row->read_us > book->roots[root].mark_us) {
        return false;
    }
    *cand = (disk_look_hurry_cand){.row_idx = row_idx, .valid = 1u};
    if (row->read_us != 0) {
        cand->diff = disk_look_abs_diff(row->bytes, row->base_bytes);
        cand->size = row->bytes;
    }
    return true;
}

static bool disk_look_hurry_better(const disk_look_hurry_cand *left, const disk_look_hurry_cand *right) {
    if (left->diff != right->diff) {
        return left->diff > right->diff;
    }
    if (left->size != right->size) {
        return left->size > right->size;
    }
    return left->row_idx < right->row_idx;
}

static uint32_t disk_look_hurry_next(const disk_book *book, uint8_t root, disk_look_hurry_cand *cand) {
    disk_look_hurry_cand prev = *cand;
    uint32_t left = 0u;
    cand->valid = 0u;
    for (uint32_t idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        disk_look_hurry_cand cur = {0};
        if (!disk_look_hurry_row(book, idx, root, &cur) || (prev.valid != 0u && !disk_look_hurry_better(&prev, &cur))) {
            continue;
        }
        left++;
        if (cand->valid == 0u || disk_look_hurry_better(&cur, cand)) {
            *cand = cur;
        }
    }
    return left;
}

static bool disk_look_hurry(const disk_look_ask *ask, core_buf_t *into, disk_look_plan *plan) {
    disk_look_step step = {.into = into, .urgent = DISK_LOOK_HURRY_ITEMS};
    disk_look_hurry_cand cand = {0};
    uint8_t root = 0u;
    uint32_t total;
    uint32_t left;
    if (!disk_look_fallen(ask->book, ask->now_us, &root)) {
        return false;
    }
    total = disk_look_hurry_next(ask->book, root, &cand);
    left = total;
    while (left > 0u && step.items < DISK_LOOK_HURRY_ITEMS) {
        disk_look_put_row(&step, &ask->book->rows[cand.row_idx]);
        left = disk_look_hurry_next(ask->book, root, &cand);
    }
    if (step.items == 0u) {
        return false;
    }
    *plan = (disk_look_plan){.items = step.items, .waiting = total - step.items, .hurry = 1u, .root = root};
    return true;
}

static bool disk_look_fits(const core_buf_t *into) {
    if (into->data == NULL || into->overflow || into->cap < DISK_LOOK_TEXT_MAX) {
        return false;
    }
    return into->len <= into->cap - DISK_LOOK_TEXT_MAX;
}

bool disk_look_write(const disk_look_ask *ask, core_buf_t *into, disk_look_plan *plan) {
    if (ask == NULL || ask->book == NULL || ask->room == NULL || into == NULL || plan == NULL) {
        return false;
    }
    if (!disk_look_fits(into)) {
        return false;
    }
    if (!disk_look_hurry(ask, into, plan)) {
        disk_look_normal(ask, into, plan);
    }
    return true;
}
