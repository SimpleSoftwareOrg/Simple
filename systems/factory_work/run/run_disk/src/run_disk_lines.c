#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_disk/src/run_disk_glue.h"

static void take_free(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    const diskline *line = &scratch->line;
    const disk_book_root *root = &scratch->state.book.roots[line->root];
    core_str_t path = {.ptr = (const char *)line->path, .len = line->path_len};
    run_disk_free record = {.free = line->free_bytes, .size = line->size_bytes, .floor = line->floor_bytes,
                            .path_bytes = line->path_len, .root = line->root, .state = line->state,
                            .level = disk_book_level(root, line->free_bytes, line->state, head->time_us)};
    if (scratch->free_sent >= RUN_DISK_LINES_MOST || !disk_book_free_news(root, &record, path)) return;
    scratch->free_sent++;
    run_disk_send_free(out, scratch, head, &record);
}

static bool line_is_known(const run_disk_scratch *scratch) {
    return run_disk_root_active(&scratch->state.book.roots[scratch->line.root]);
}

static bool row_has_room(const run_disk_scratch *scratch, const disk_book_row *row) {
    return row != NULL || scratch->state.book.used < DISK_BOOK_ROWS;
}

static void take_size(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    const diskline *line = &scratch->line;
    const disk_book_row *row = disk_book_find(&scratch->state.book, line->number);
    run_disk_size record = {.number = line->number, .bytes = line->bytes, .rebuild_bytes = line->rebuild,
                            .entries = line->entries, .newest_us = line->newest_us, .took_ms = line->took_ms,
                            .name_bytes = line->name_len, .root = line->root, .state = line->state,
                            .hidden = line->hidden, .cut = line->cut};
    if (scratch->answers >= RUN_DISK_ANSWERS_MOST || !line_is_known(scratch) || !row_has_room(scratch, row)) return;
    scratch->answers++;
    run_disk_label(scratch, row, head->time_us, &record);
    if (disk_book_news(row, &record)) {
        run_disk_send_size(out, scratch, head, &record);
        return;
    }
    scratch->same[scratch->same_count] = line->number;
    scratch->same_count++;
}

static void take_found(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    const diskline *line = &scratch->line;
    const disk_book_row *row = disk_book_find(&scratch->state.book, line->number);
    run_disk_size record = {.number = line->number, .name_bytes = line->name_len, .root = line->root,
                            .state = RUN_DISK_STATE_FOUND, .hidden = line->hidden, .cut = line->cut};
    if (scratch->found_sent >= RUN_DISK_FOUND_MOST || !line_is_known(scratch) || !row_has_room(scratch, row)) return;
    if (row != NULL && !run_disk_found_differs(row, line)) return;
    scratch->found_sent++;
    run_disk_send_size(out, scratch, head, &record);
}

static void take_gone(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    const diskline *line = &scratch->line;
    run_disk_size record = {.number = line->number, .root = line->root, .state = RUN_DISK_STATE_GONE};
    if (scratch->answers >= RUN_DISK_ANSWERS_MOST || !line_is_known(scratch)) return;
    if (disk_book_find(&scratch->state.book, line->number) == NULL) return;
    scratch->answers++;
    run_disk_send_size(out, scratch, head, &record);
}

static void take_end(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    for (uint32_t place = scratch->line.root + 1u; place < DISK_BOOK_ROOTS; place++) {
        const disk_book_root *root = &scratch->state.book.roots[place];
        run_disk_free gone = {.path_bytes = root->path_bytes, .root = place & UINT8_MAX,
                              .state = RUN_DISK_STATE_GONE, .level = RUN_DISK_ENOUGH};
        if (run_disk_root_active(root)) run_disk_send_free(out, scratch, head, &gone);
    }
}

void run_disk_take_line(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    if (scratch->line.kind == DISKLINE_FREE) take_free(out, scratch, head);
    else if (scratch->line.kind == DISKLINE_SIZE) take_size(out, scratch, head);
    else if (scratch->line.kind == DISKLINE_FOUND) take_found(out, scratch, head);
    else if (scratch->line.kind == DISKLINE_GONE) take_gone(out, scratch, head);
    else if (scratch->line.kind == DISKLINE_END) take_end(out, scratch, head);
}
