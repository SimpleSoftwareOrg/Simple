#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/page_rows/page_rows.h"
#include "systems/factory_work/run/patch_page/patch_page.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"
#include "systems/factory_work/run/said_page/said_page.h"

_Static_assert(RUN_SHOW_LINES_MAX == PAGE_ROWS_LINES_MAX, "the event names as many lines as the page");

static void ask_patch(const run_ledger_row *row, uint32_t part, ev_out *out) {
    run_show_read read = {.run_id = row->run_id, .part = part, .bytes = row->patch_bytes, .source = RUN_SOURCE_SCREEN, .what = RUN_SHOW_PATCH};
    memcpy(read.hash, row->patch, sizeof read.hash);
    run_screen_emit_read(out, &read);
}

static void ask_said(const run_ledger_row *row, uint32_t part, ev_out *out) {
    run_said_read read = {.run_id = row->run_id, .part = part, .bytes = row->said.bytes, .source = RUN_SOURCE_SCREEN,
                          .status = row->said.status, .claims = run_ledger_claims(row)};
    memcpy(read.hash, row->said.hash, sizeof read.hash);
    memcpy(read.report, row->report, sizeof read.report);
    run_screen_emit_said(out, &read);
}

static uint64_t followed_next(const run_view *screen, const run_show_asked *event) {
    if (event->what == RUN_SHOW_LOG && event->run_id != 0u) return event->run_id;
    if (event->what == RUN_SHOW_LOG || event->what == RUN_SHOW_DISK) return screen->run_id;
    return run_screen_followed(screen);
}

static void keep_fresh(const ev_view *view, const run_show_asked *event, ev_out *out) {
    const run_view *screen = run_screen_read_view(view);
    clockwake_need need = {.seconds = event->what == RUN_SHOW_DISK ? RUN_SCREEN_DISK_S : 0u, .data_time = false};
    uint64_t before = run_screen_followed(screen);
    uint64_t next;
    bool asks;
    if (screen == NULL) return;
    next = followed_next(screen, event);
    asks = next != before && run_screen_ask_last(view, next, out);
    if (asks || before != screen->run_id) need.seconds = RUN_SCREEN_ASK_S;
    clockwake_after_step(out, RUN_CLOCK_WAKE, need, screen->wake_s);
}

static page_ask ask_of(const run_show_part *shown) {
    return (page_ask){.part = shown->part, .width = RUN_SHOW_WIDTH, .bytes = RUN_SHOW_TEXT_MAX, .rows = RUN_SHOW_ROWS_MAX};
}

static void send_part(run_show_part *shown, const page_got *page, const core_buf_t *text, ev_out *out) {
    uint32_t bytes = core_at_most_u32(core_buf_len(text), RUN_SHOW_TEXT_MAX);
    unsigned char *tail;
    shown->status = page->parts > 0u ? RUN_SHOW_WHOLE : RUN_SHOW_LOST;
    shown->parts = page->parts;
    shown->rows = page->rows;
    shown->marked = page->marked;
    shown->text_bytes = bytes;
    memcpy(shown->lines, page->lines, sizeof shown->lines);
    tail = run_screen_emit_part(out, shown, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) memcpy(tail, core_buf_cstr(text), bytes);
    ev_commit(out);
}

static run_screen_scratch *room_of(ev_out *out, core_buf_t *text) {
    uint32_t scratch_bytes = 0;
    run_screen_scratch *room = ev_scratch(out, &scratch_bytes);
    if (room == NULL || scratch_bytes < sizeof *room) return NULL;
    CORE_BUF_START(text, room->text);
    return room;
}

void run_screen_on_show_read(const ev_view *view, const ev_head *head, const run_show_read *event, ev_out *out) {
    run_show_part shown = {.run_id = event->run_id, .bytes = event->bytes, .part = event->part, .what = RUN_SHOW_PATCH};
    page_ask ask = ask_of(&shown);
    page_got page = {0};
    uint32_t len = 0;
    core_buf_t text;
    const unsigned char *bytes;
    (void)head;
    if (event->source != RUN_SOURCE_SCREEN || event->what != RUN_SHOW_PATCH || room_of(out, &text) == NULL) return;
    memcpy(shown.hash, event->hash, sizeof shown.hash);
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes != NULL && len == event->bytes) page = patch_page_write(&text, (core_str_t){(const char *)bytes, len}, &ask);
    send_part(&shown, &page, &text, out);
}

static page_got note_page(core_buf_t *into, core_str_t note, const page_ask *ask) {
    page_rows pen = {.into = into, .ask = ask};
    size_t from = 0;
    while (from < note.len) {
        const char *end = memchr(note.ptr + from, '\n', note.len - from);
        size_t len = end == NULL ? note.len - from : (size_t)(end - note.ptr) - from;
        page_rows_quote(&pen, PAGE_ROWS_THEIRS, (core_str_t){note.ptr + from, len});
        from += len + 1u;
    }
    return page_rows_end(&pen);
}

static void send_note(const ev_view *view, const run_ledger_row *row, uint32_t part, ev_out *out) {
    run_show_part shown = {.run_id = row->run_id, .part = part, .what = RUN_SHOW_NOTE};
    const run_screen_note *note = run_screen_note_of(run_screen_read_view(view), row->run_id);
    page_ask ask = ask_of(&shown);
    ask.rows = RUN_SCREEN_NOTE_MAX + 1u;
    page_got page = {0};
    core_buf_t text;
    if (room_of(out, &text) == NULL) return;
    if (note != NULL && !run_screen_note_withheld(row)) page = note_page(&text, (core_str_t){note->text, note->bytes}, &ask);
    send_part(&shown, &page, &text, out);
}

void run_screen_on_show_asked(const ev_view *view, const ev_head *head, const run_show_asked *event, ev_out *out) {
    const run_ledger_row *row = run_ledger_find(run_screen_read_ledger(view), event->run_id);
    (void)head;
    if (event->what == RUN_SHOW_PATCH && run_ledger_has_patch(row)) ask_patch(row, event->part, out);
    if (event->what == RUN_SHOW_SAID && run_ledger_has_words(row)) ask_said(row, event->part, out);
    if (event->what == RUN_SHOW_NOTE && row != NULL && row->parent != 0u) send_note(view, row, event->part, out);
    keep_fresh(view, event, out);
}

static core_str_t stored_of(const ev_view *view, const uint8_t *hash) {
    uint32_t len = 0;
    const unsigned char *bytes = ev_view_blob(view, hash, &len);
    return bytes == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)bytes, len};
}

void run_screen_on_said_read(const ev_view *view, const ev_head *head, const run_said_read *event, ev_out *out) {
    run_show_part shown = {.run_id = event->run_id, .bytes = event->bytes, .part = event->part, .what = RUN_SHOW_SAID};
    page_ask ask = ask_of(&shown);
    said_page_from from;
    core_buf_t text;
    run_screen_scratch *room;
    page_got page;
    (void)head;
    if (event->source != RUN_SOURCE_SCREEN) return;
    room = room_of(out, &text);
    if (room == NULL) return;
    from = (said_page_from){.said = stored_of(view, event->hash), .report = stored_of(view, event->report), .room = &room->words,
                            .status = event->status, .claims = event->claims};
    memcpy(shown.hash, event->hash, sizeof shown.hash);
    page = said_page_write(&text, &from, &ask);
    send_part(&shown, &page, &text, out);
}

static void open_live(run_screen_patch *patch, const ev_head *head, const run_show_asked *event) {
    patch->run_id = event->run_id;
    patch->key = head->seq;
    patch->shown_us = head->time_us;
    patch->rows = 0;
    patch->text_bytes = 0;
    memset(patch->text, 0, sizeof patch->text);
    patch->marked = 0;
    patch->what = event->what;
    patch->open = 1;
}

void run_screen_view_on_show_asked(run_view *screen, const ev_head *head, const run_show_asked *event) {
    uint64_t before = run_screen_followed(screen);
    bool logs = event->what == RUN_SHOW_LOG;
    if (event->what == RUN_SHOW_DISK || (logs && event->run_id != 0u)) open_live(&screen->patch, head, event);
    if (logs && event->run_id == 0u && screen->patch.open != 0u) {
        screen->patch.open = 0;
        screen->patch.shown_us = head->time_us;
    }
    run_screen_turn(screen, before);
}

static run_screen_read read_after(const run_screen_patch *patch, const run_show_part *event) {
    run_screen_read read = patch->read;
    if (event->what != RUN_SHOW_PATCH) return read;
    if (read.run_id != event->run_id || memcmp(read.hash, event->hash, sizeof read.hash) != 0) read = (run_screen_read){.run_id = event->run_id};
    memcpy(read.hash, event->hash, sizeof read.hash);
    if (event->status != RUN_SHOW_WHOLE) read.parts = 0;
    else if (event->part == read.parts) read.parts++;
    return read;
}

static void keep_facts(run_screen_patch *patch, const run_show_part *event) {
    patch->run_id = event->run_id;
    patch->bytes = event->bytes;
    patch->part = event->part;
    patch->parts = event->parts;
    patch->rows = event->rows;
    patch->marked = event->marked;
    patch->status = event->status;
    patch->what = event->what;
    memcpy(patch->lines, event->lines, sizeof patch->lines);
    memcpy(patch->hash, event->hash, sizeof patch->hash);
}

static bool is_dropped(const run_view *screen, const run_show_part *part) {
    const run_screen_note *note = part->what == RUN_SHOW_NOTE ? run_screen_note_of(screen, part->run_id) : NULL;
    return note != NULL && note->bytes == 0u;
}

static void open_part(run_screen_patch *patch, const ev_head *head, const run_show_part *event, ev_bytes tail) {
    run_screen_read read = read_after(patch, event);
    memset(patch, 0, sizeof *patch);
    keep_facts(patch, event);
    patch->key = head->seq;
    patch->shown_us = head->time_us;
    patch->read = read;
    patch->open = 1;
    patch->text_bytes = tail.len;
    if (tail.len > 0u) memcpy(patch->text, tail.bytes, tail.len);
}

void run_screen_view_on_show_part(run_view *screen, const ev_head *head, const run_show_part *event, ev_bytes tail) {
    uint64_t before = run_screen_followed(screen);
    if (event->what != RUN_SHOW_PATCH && event->what != RUN_SHOW_SAID && event->what != RUN_SHOW_NOTE) return;
    if (tail.len != event->text_bytes || tail.len > sizeof screen->patch.text) return;
    if (event->status == RUN_SHOW_WHOLE && event->part >= event->parts) return;
    open_part(&screen->patch, head, event, tail);
    if (is_dropped(screen, event)) run_screen_blank_note_page(&screen->patch, head->seq);
    run_screen_turn(screen, before);
}
