#include <string.h>

#include "systems/factory_work/run/disk_book/src/disk_book_internal.h"

static void disk_book_sat_inc(uint32_t *counter) {
    if (*counter < UINT32_MAX) {
        (*counter)++;
    }
}

static uint32_t disk_book_find_idx(const disk_book *book, uint64_t number) {
    uint32_t idx;
    for (idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        if (book->rows[idx].used != 0u && book->rows[idx].number == number) {
            return idx;
        }
    }
    return DISK_BOOK_ROWS;
}

static uint32_t disk_book_free_idx(const disk_book *book) {
    uint32_t idx;
    for (idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        if (book->rows[idx].used == 0u) {
            return idx;
        }
    }
    return DISK_BOOK_ROWS;
}

static void disk_book_remove_row(disk_book *book, uint32_t idx) {
    if (idx < DISK_BOOK_ROWS && book->rows[idx].used != 0u) {
        (void)memset(&book->rows[idx], 0, sizeof book->rows[idx]);
        if (book->used > 0u) {
            book->used--;
        }
    }
}

static void disk_book_clear_root(disk_book *book, uint8_t root_idx) {
    uint32_t idx;
    if (root_idx >= DISK_BOOK_ROOTS) {
        return;
    }
    for (idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        if (book->rows[idx].used != 0u && book->rows[idx].root == root_idx) {
            disk_book_remove_row(book, idx);
        }
    }
    (void)memset(&book->roots[root_idx], 0, sizeof book->roots[root_idx]);
    book->roots[root_idx].state = RUN_DISK_STATE_GONE;
}

static bool disk_book_same_path(const disk_book_root *root, const unsigned char *path, uint16_t path_bytes) {
    if (!disk_book_root_active(root) || root->path_bytes != path_bytes) {
        return false;
    }
    return memcmp(root->path, path, path_bytes) == 0;
}

static void disk_book_drop_other_path(disk_book *book, uint8_t skip_idx, const unsigned char *path, uint16_t path_bytes) {
    uint8_t idx;
    for (idx = 0u; idx < DISK_BOOK_ROOTS; idx++) {
        if (idx != skip_idx && disk_book_same_path(&book->roots[idx], path, path_bytes)) {
            disk_book_clear_root(book, idx);
        }
    }
}

static bool disk_book_free_valid(const run_disk_free *event, uint32_t len) {
    if (event->path_bytes < 1u || event->path_bytes > RUN_DISK_PATH_MAX) {
        return false;
    }
    if (len != RUN_DISK_FREE_BYTES + (uint32_t)event->path_bytes) {
        return false;
    }
    return event->root <= RUN_DISK_ROOT_MAX && event->state <= RUN_DISK_STATE_GONE && event->level <= RUN_DISK_BELOW;
}

static const uint64_t DISK_BOOK_MARK_WINDOW_FACTOR = 2u;

static void disk_book_set_marks(disk_book_root *root, uint64_t last_free, int64_t time_us) {
    uint64_t age = disk_book_age_us(time_us, root->next_us);
    if (root->mark_us == 0) {
        root->mark_free = root->free;
        root->mark_us = time_us;
    } else if (age < DISK_BOOK_MARK_STEP_US) {
        return;
    } else if (age < DISK_BOOK_MARK_WINDOW_FACTOR * DISK_BOOK_MARK_STEP_US) {
        root->mark_free = root->next_free;
        root->mark_us = root->next_us;
    } else {
        root->mark_free = last_free;
        root->mark_us = time_us - (int64_t)DISK_BOOK_MARK_STEP_US;
    }
    root->next_free = root->free;
    root->next_us = time_us;
}

static void disk_book_write_root(disk_book_root *root, const run_disk_free *event, int64_t time_us) {
    uint64_t last_free = root->free;
    root->floor = event->floor;
    root->seen_us = time_us;
    root->state = event->state;
    root->level = event->level;
    if (event->state == RUN_DISK_STATE_UNREADABLE) {
        return;
    }
    root->free = event->free;
    root->size = event->size;
    disk_book_set_marks(root, last_free, time_us);
}

static void disk_book_apply_free(disk_book *book, const ev_head *head, const run_disk_free *event, const unsigned char *path) {
    disk_book_root *root = &book->roots[event->root];
    if (event->state == RUN_DISK_STATE_GONE) {
        disk_book_clear_root(book, event->root);
        return;
    }
    disk_book_drop_other_path(book, event->root, path, event->path_bytes);
    if (!disk_book_same_path(root, path, event->path_bytes)) {
        disk_book_clear_root(book, event->root);
        root->path_bytes = event->path_bytes;
        (void)memcpy(root->path, path, event->path_bytes);
    }
    disk_book_write_root(root, event, head->time_us);
}

static bool disk_book_found_zero(const run_disk_size *event) {
    return event->bytes == 0u && event->rebuild_bytes == 0u && event->entries == 0u &&
           event->newest_us == 0 && event->took_ms == 0u;
}

static bool disk_book_size_bounds_ok(const run_disk_size *event, uint32_t len) {
    if (event->name_bytes > RUN_DISK_NAME_MAX || len != RUN_DISK_SIZE_BYTES + (uint32_t)event->name_bytes) {
        return false;
    }
    if (event->root > RUN_DISK_ROOT_MAX || event->state > RUN_DISK_STATE_FOUND || event->label > RUN_DISK_LABEL_KEEP) {
        return false;
    }
    return event->hidden <= 1u && event->cut <= 1u;
}

static bool disk_book_size_rules_ok(const run_disk_size *event) {
    if (event->rebuild_bytes > event->bytes || event->newest_us < 0) {
        return false;
    }
    if (event->state == RUN_DISK_STATE_FOUND && !disk_book_found_zero(event)) {
        return false;
    }
    if ((event->label == RUN_DISK_LABEL_GARBAGE || event->label == RUN_DISK_LABEL_REBUILD) &&
        event->state != RUN_DISK_STATE_WHOLE) {
        return false;
    }
    return true;
}

static bool disk_book_size_valid(const disk_book *book, const run_disk_size *event, uint32_t len) {
    if (!disk_book_size_bounds_ok(event, len) || !disk_book_size_rules_ok(event)) {
        return false;
    }
    return disk_book_root_active(&book->roots[event->root]);
}

static void disk_book_copy_name(disk_book_row *row, const unsigned char *name, uint16_t name_bytes) {
    (void)memset(row->name, 0, sizeof row->name);
    row->name_bytes = name_bytes;
    if (name_bytes > 0u) {
        (void)memcpy(row->name, name, name_bytes);
    }
}

static void disk_book_write_reading(disk_book_row *row, const ev_head *head, const run_disk_size *event) {
    row->read_us = head->time_us;
    row->bytes = event->bytes;
    row->rebuild_bytes = event->rebuild_bytes;
    row->entries = event->entries;
    row->newest_us = event->newest_us;
    row->run_id = event->run_id;
    row->took_ms = event->took_ms;
    row->root = event->root;
    row->state = event->state;
    row->label = event->label;
    row->reason = event->reason;
    row->hidden = event->hidden;
    row->cut = event->cut;
    row->used = 1u;
    row->reserved = 0u;
    row->number = event->number;
}

static void disk_book_apply_reading(disk_book_row *row, const ev_head *head, const run_disk_size *event, const unsigned char *name) {
    if (row->read_us == 0) {
        row->base_bytes = event->bytes;
        row->base_us = head->time_us;
        row->base_state = event->state;
        row->changed = 1u;
    } else {
        row->changed = (event->bytes != row->bytes || event->newest_us != row->newest_us) ? 1u : 0u;
        if (disk_book_age_us(head->time_us, row->base_us) >= DISK_BOOK_DAY_US) {
            row->base_bytes = row->bytes;
            row->base_us = row->read_us;
            row->base_state = row->state;
        }
    }
    disk_book_write_reading(row, head, event);
    disk_book_copy_name(row, name, event->name_bytes);
}

static void disk_book_apply_found(disk_book_row *row, const run_disk_size *event, const unsigned char *name, bool fresh) {
    if (fresh) {
        (void)memset(row, 0, sizeof *row);
        row->number = event->number;
        row->root = event->root;
        row->state = RUN_DISK_STATE_FOUND;
        row->used = 1u;
    }
    row->run_id = event->run_id;
    row->label = event->label;
    row->reason = event->reason;
    row->hidden = event->hidden;
    row->cut = event->cut;
    disk_book_copy_name(row, name, event->name_bytes);
}

static uint32_t disk_book_take_slot(disk_book *book, uint64_t number, uint8_t root, bool *fresh_out) {
    uint32_t idx = disk_book_find_idx(book, number);
    if (idx < DISK_BOOK_ROWS) {
        if (book->rows[idx].root != root) {
            (void)memset(&book->rows[idx], 0, sizeof book->rows[idx]);
            *fresh_out = true;
        } else {
            *fresh_out = false;
        }
        return idx;
    }
    idx = disk_book_free_idx(book);
    if (idx >= DISK_BOOK_ROWS) {
        disk_book_sat_inc(&book->full);
        return DISK_BOOK_ROWS;
    }
    book->used++;
    *fresh_out = true;
    return idx;
}

static void disk_book_apply_size(disk_book *book, const ev_head *head, const run_disk_size *event, const unsigned char *name) {
    bool fresh = false;
    uint32_t idx;
    if (event->state == RUN_DISK_STATE_GONE) {
        disk_book_remove_row(book, disk_book_find_idx(book, event->number));
        return;
    }
    idx = disk_book_take_slot(book, event->number, event->root, &fresh);
    if (idx >= DISK_BOOK_ROWS) {
        return;
    }
    if (event->state == RUN_DISK_STATE_FOUND) {
        disk_book_apply_found(&book->rows[idx], event, name, fresh);
        return;
    }
    disk_book_apply_reading(&book->rows[idx], head, event, name);
}

static void disk_book_mark_unknown(disk_book *book, uint64_t number) {
    uint32_t idx = disk_book_find_idx(book, number);
    if (idx < DISK_BOOK_ROWS) {
        book->rows[idx].label = RUN_DISK_LABEL_UNKNOWN;
        book->rows[idx].reason = 0u;
    }
}

void disk_book_init(disk_book *book) {
    uint8_t idx;
    if (book == NULL) {
        return;
    }
    (void)memset(book, 0, sizeof *book);
    for (idx = 0u; idx < DISK_BOOK_ROOTS; idx++) {
        book->roots[idx].state = RUN_DISK_STATE_GONE;
    }
}

const disk_book_row *disk_book_find(const disk_book *book, uint64_t number) {
    uint32_t idx;
    if (book == NULL) {
        return NULL;
    }
    idx = disk_book_find_idx(book, number);
    return idx < DISK_BOOK_ROWS ? &book->rows[idx] : NULL;
}

void disk_book_take_free(disk_book *book, const ev_head *head, const run_disk_free *event, ev_bytes tail) {
    if (book == NULL || head == NULL || event == NULL) {
        return;
    }
    if (tail.bytes == NULL || !disk_book_free_valid(event, RUN_DISK_FREE_BYTES + tail.len)) {
        disk_book_sat_inc(&book->odd);
        return;
    }
    disk_book_apply_free(book, head, event, tail.bytes);
}

void disk_book_on_free(disk_book *book, const ev_head *head, ev_bytes payload) {
    run_disk_free event;
    if (book == NULL || head == NULL) {
        return;
    }
    if (payload.bytes == NULL || payload.len < RUN_DISK_FREE_BYTES) {
        disk_book_sat_inc(&book->odd);
        return;
    }
    (void)memcpy(&event, payload.bytes, RUN_DISK_FREE_BYTES);
    disk_book_take_free(book, head, &event,
                        (ev_bytes){.bytes = payload.bytes + RUN_DISK_FREE_BYTES, .len = payload.len - RUN_DISK_FREE_BYTES});
}

void disk_book_take_size(disk_book *book, const ev_head *head, const run_disk_size *event, ev_bytes tail) {
    if (book == NULL || head == NULL || event == NULL) {
        return;
    }
    if (tail.bytes == NULL || !disk_book_size_valid(book, event, RUN_DISK_SIZE_BYTES + tail.len)) {
        disk_book_mark_unknown(book, event->number);
        disk_book_sat_inc(&book->odd);
        return;
    }
    disk_book_apply_size(book, head, event, tail.bytes);
}

void disk_book_on_size(disk_book *book, const ev_head *head, ev_bytes payload) {
    run_disk_size event;
    if (book == NULL || head == NULL) {
        return;
    }
    if (payload.bytes == NULL || payload.len < RUN_DISK_SIZE_BYTES) {
        disk_book_sat_inc(&book->odd);
        return;
    }
    (void)memcpy(&event, payload.bytes, RUN_DISK_SIZE_BYTES);
    disk_book_take_size(book, head, &event,
                        (ev_bytes){.bytes = payload.bytes + RUN_DISK_SIZE_BYTES, .len = payload.len - RUN_DISK_SIZE_BYTES});
}

static void disk_book_apply_same(disk_book *book, int64_t time_us, const unsigned char *tail, uint32_t records) {
    uint32_t item;
    for (item = 0u; item < records; item++) {
        uint64_t number = 0u;
        uint32_t idx;
        (void)memcpy(&number, tail + item * RUN_DISK_SEEN_BYTES, sizeof number);
        idx = disk_book_find_idx(book, number);
        if (idx < DISK_BOOK_ROWS && book->rows[idx].read_us == 0) {
            disk_book_sat_inc(&book->odd);
        } else if (idx < DISK_BOOK_ROWS) {
            book->rows[idx].read_us = time_us;
            book->rows[idx].changed = 0u;
        }
    }
}

void disk_book_take_same(disk_book *book, const ev_head *head, const run_disk_same *event, ev_bytes tail) {
    if (book == NULL || head == NULL || event == NULL) {
        return;
    }
    if (tail.bytes == NULL || event->records < 1u || event->records > RUN_DISK_SAME_MAX ||
        tail.len != event->records * RUN_DISK_SEEN_BYTES) {
        disk_book_sat_inc(&book->odd);
        return;
    }
    disk_book_apply_same(book, head->time_us, tail.bytes, event->records);
}

void disk_book_on_same(disk_book *book, const ev_head *head, ev_bytes payload) {
    run_disk_same event;
    if (book == NULL || head == NULL) {
        return;
    }
    if (payload.bytes == NULL || payload.len < RUN_DISK_SAME_BYTES) {
        disk_book_sat_inc(&book->odd);
        return;
    }
    (void)memcpy(&event, payload.bytes, RUN_DISK_SAME_BYTES);
    disk_book_take_same(book, head, &event,
                        (ev_bytes){.bytes = payload.bytes + RUN_DISK_SAME_BYTES, .len = payload.len - RUN_DISK_SAME_BYTES});
}
