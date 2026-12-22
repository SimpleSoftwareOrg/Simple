#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/patch_page/patch_page.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

void run_screen_on_show_asked(const ev_view *view, const ev_head *head, const run_show_asked *event, ev_out *out) {
    const run_ledger_row *row = run_ledger_find(run_screen_read_ledger(view), event->run_id);
    run_show_read read = {.run_id = event->run_id, .part = event->part, .source = RUN_SOURCE_SCREEN, .what = RUN_SHOW_PATCH};
    (void)head;
    if (event->what != RUN_SHOW_PATCH || !run_ledger_has_patch(row)) return;
    read.bytes = row->patch_bytes;
    memcpy(read.hash, row->patch, sizeof read.hash);
    (void)run_screen_emit_read(out, &read);
}

static uint32_t write_part(run_show_part *shown, core_str_t patch, run_screen_scratch *room) {
    const patch_page_ask ask = {.part = shown->part, .width = RUN_SHOW_WIDTH, .bytes = RUN_SHOW_TEXT_MAX, .rows = RUN_SHOW_ROWS_MAX};
    patch_page page;
    core_buf_t text;
    (void)core_buf_init(&text, room->text, sizeof room->text);
    page = patch_page_write(&text, patch, &ask);
    shown->parts = page.parts;
    shown->rows = page.rows;
    shown->hidden = page.hidden;
    return core_buf_len(&text) & UINT32_MAX;
}

static void read_shown(const ev_view *view, run_show_part *shown, run_screen_scratch *room) {
    uint32_t len = 0;
    const unsigned char *bytes = ev_view_blob(view, shown->hash, &len);
    if (bytes == NULL || len != shown->bytes) return;
    shown->status = RUN_SHOW_WHOLE;
    shown->text_bytes = write_part(shown, (core_str_t){(const char *)bytes, len}, room);
}

void run_screen_on_show_read(const ev_view *view, const ev_head *head, const run_show_read *event, ev_out *out) {
    run_show_part shown = {.run_id = event->run_id, .bytes = event->bytes, .part = event->part, .status = RUN_SHOW_LOST,
                           .what = event->what};
    uint32_t scratch_bytes = 0;
    run_screen_scratch *room = ev_scratch(out, &scratch_bytes);
    unsigned char *tail;
    (void)head;
    if (event->source != RUN_SOURCE_SCREEN || event->what != RUN_SHOW_PATCH || room == NULL || scratch_bytes < sizeof *room) return;
    memcpy(shown.hash, event->hash, sizeof shown.hash);
    read_shown(view, &shown, room);
    tail = run_screen_emit_part(out, &shown, shown.text_bytes);
    if (tail == NULL) return;
    if (shown.text_bytes > 0u) memcpy(tail, room->text, shown.text_bytes);
    ev_commit(out);
}

void run_screen_view_on_show_asked(run_view *screen, const ev_head *head, const run_show_asked *event) {
    (void)head;
    if (event->what == RUN_SHOW_LOG) screen->patch.open = 0;
}

void run_screen_view_on_show_part(run_view *screen, const ev_head *head, const run_show_part *event, ev_bytes tail) {
    run_screen_patch *patch = &screen->patch;
    if (event->what != RUN_SHOW_PATCH || tail.len != event->text_bytes || tail.len > sizeof patch->text) return;
    if (event->status == RUN_SHOW_WHOLE && event->part >= event->parts) return;
    memset(patch, 0, sizeof *patch);
    patch->run_id = event->run_id;
    patch->key = head->seq;
    patch->bytes = event->bytes;
    patch->part = event->part;
    patch->parts = event->parts;
    patch->rows = event->rows;
    patch->hidden = event->hidden;
    patch->text_bytes = tail.len;
    patch->status = event->status;
    patch->open = 1;
    memcpy(patch->hash, event->hash, sizeof patch->hash);
    if (tail.len > 0u) memcpy(patch->text, tail.bytes, tail.len);
}
