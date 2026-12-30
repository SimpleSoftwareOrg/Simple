#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_output/src/run_output_internal.h"

typedef struct output_cursor {
    const ev_view *view;
    const run_output_stream *stream;
    const unsigned char *bytes;
    uint32_t len;
    uint32_t pos;
    uint32_t chunk;
    uint32_t windows;
    uint8_t status;
    bool ended;
} output_cursor;

static bool cursor_stop(output_cursor *cursor, uint8_t status) {
    cursor->status = status;
    cursor->ended = true;
    return false;
}

static bool cursor_load(output_cursor *cursor, uint32_t chunk) {
    const run_output_chunk *row = &cursor->stream->chunks[chunk];
    if (cursor->windows >= RUN_OUTPUT_WINDOWS) return cursor_stop(cursor, RUN_OUTPUT_CUT);
    cursor->windows++;
    cursor->chunk = chunk;
    cursor->pos = 0;
    cursor->len = 0;
    cursor->bytes = row->missing != 0u ? NULL : ev_view_blob(cursor->view, row->hash, &cursor->len);
    if (cursor->bytes == NULL) return cursor_stop(cursor, RUN_OUTPUT_MISSING);
    return true;
}

static bool cursor_next(output_cursor *cursor, uint8_t *byte) {
    while (!cursor->ended && cursor->pos >= cursor->len) {
        if (cursor->chunk + 1u >= cursor->stream->count) return cursor_stop(cursor, cursor->status);
        if (!cursor_load(cursor, cursor->chunk + 1u)) return false;
    }
    if (cursor->ended) return false;
    *byte = cursor->bytes[cursor->pos];
    cursor->pos++;
    return true;
}

static bool cursor_skip(output_cursor *cursor, uint32_t newlines) {
    uint32_t seen = 0;
    uint8_t byte = 0;
    while (seen < newlines && cursor_next(cursor, &byte)) {
        if (byte == RUN_OUTPUT_NEWLINE) seen++;
    }
    return seen == newlines;
}

static bool read_line(output_cursor *cursor, run_output_text *text) {
    uint8_t byte = 0;
    bool any = false;
    while (cursor_next(cursor, &byte)) {
        any = true;
        if (byte == RUN_OUTPUT_NEWLINE) {
            run_output_text_end(text, false);
            return true;
        }
        run_output_text_byte(text, byte);
    }
    if (any) run_output_text_end(text, cursor->status != RUN_OUTPUT_WHOLE);
    return any;
}

static uint32_t locate(const run_output_stream *stream, uint64_t first, uint32_t *skip) {
    uint64_t seen = stream->kept_from;
    *skip = 0;
    if (first == seen) return 0;
    for (uint32_t index = 0; index < stream->count; index++) {
        const run_output_chunk *row = &stream->chunks[index];
        if (first < seen + row->lines || (first == seen + row->lines && row->open != 0u)) {
            *skip = core_at_most_u32(first - seen, row->lines);
            return index;
        }
        seen += row->lines;
    }
    return stream->count;
}

static void plan(const run_output_stream *stream, const run_output_wanted *event, run_output_window *window) {
    uint64_t total = run_output_total(stream);
    uint64_t first = event->first;
    uint64_t left;
    if (event->from_end != 0u) first = total > event->count ? total - event->count : 0u;
    if (first < stream->kept_from) first = stream->kept_from;
    left = first < total ? total - first : 0u;
    window->first = first;
    window->total = total;
    window->kept_from = stream->kept_from;
    window->count = event->count;
    if (left < event->count) window->count = core_at_most_u32(left, event->count);
}

static uint32_t lines_of_a_read(const run_output_stream *stream, uint32_t chunk, uint32_t skip) {
    uint32_t lines = 0;
    for (uint32_t index = chunk; index < stream->count && index < chunk + RUN_OUTPUT_WINDOWS; index++) {
        const run_output_chunk *row = &stream->chunks[index];
        bool last = index + 1u == stream->count || index + 1u == chunk + RUN_OUTPUT_WINDOWS || row[1].missing != 0u;
        if (row->missing != 0u) break;
        lines += row->lines;
        if (last && row->open != 0u) lines++;
    }
    return lines > skip ? lines - skip : 0u;
}

uint64_t run_output_next(const run_output_stream *stream, uint64_t first) {
    uint64_t from = first > stream->kept_from ? first : stream->kept_from;
    uint32_t skip = 0;
    uint32_t lines = lines_of_a_read(stream, locate(stream, from, &skip), skip);
    if (lines == 0u) lines = 1u;
    return from + (lines < RUN_OUTPUT_LINES_MAX ? lines : RUN_OUTPUT_LINES_MAX);
}

static void read_lines(const ev_view *view, const run_output_stream *stream, run_output_window *window,
                       run_output_text *text) {
    output_cursor cursor = {.view = view, .stream = stream};
    uint32_t skip = 0;
    uint32_t chunk = locate(stream, window->first, &skip);
    uint32_t wanted = window->count;
    window->count = 0;
    if (chunk < stream->count && cursor_load(&cursor, chunk) && cursor_skip(&cursor, skip)) {
        while (window->count < wanted && read_line(&cursor, text)) window->count++;
    }
    window->status = cursor.status;
}

static uint8_t absent_status(const run_table *table, const run_output_wanted *event) {
    const run_slot *slot = run_keep_find(table, event->run_id);
    if (slot == NULL) return RUN_OUTPUT_UNKNOWN;
    return slot->chunks[event->stream - 1u] == 0u ? RUN_OUTPUT_WHOLE : RUN_OUTPUT_EVICTED;
}

static void answer(const ev_view *view, const run_output_wanted *event, run_output_window *window, run_output_text *text) {
    const run_output_log *log = run_output_find(run_output_read_index(view), event->run_id);
    const run_output_stream *stream;
    if (log == NULL) {
        window->status = absent_status(run_output_read_table(view), event);
        return;
    }
    stream = &log->streams[event->stream - 1u];
    plan(stream, event, window);
    if (window->count > 0u) read_lines(view, stream, window, text);
}

static void send_window(ev_out *out, const run_output_window *window, const run_output_text *text) {
    unsigned char *tail = run_output_emit_window(out, window, text->used);
    if (tail == NULL) return;
    if (text->used > 0u) memcpy(tail, text->bytes, text->used);
    ev_commit(out);
}

static void send_answer(const ev_view *view, const run_output_wanted *event, ev_out *out) {
    uint32_t room = 0;
    unsigned char *scratch = ev_scratch(out, &room);
    run_output_window window = {.run_id = event->run_id, .stream = event->stream};
    run_output_text text;
    run_output_text_start(&text, scratch, room);
    answer(view, event, &window, &text);
    window.text_bytes = text.used;
    send_window(out, &window, &text);
}

static void name_chunks(const run_output_stream *stream, uint32_t chunk, run_output_read *read) {
    for (uint32_t slot = 0; slot < RUN_OUTPUT_WINDOWS; slot++) {
        uint32_t index = chunk + slot;
        if (index >= stream->count || stream->chunks[index].missing != 0u) continue;
        memcpy(read->hashes + slot * RUN_OUTPUT_HASH_BYTES, stream->chunks[index].hash, RUN_OUTPUT_HASH_BYTES);
    }
}

static void send_read(const run_output_stream *stream, const run_output_wanted *event, ev_out *out) {
    run_output_read read = {.run_id = event->run_id, .first = event->first, .count = event->count,
                            .stream = event->stream, .from_end = event->from_end};
    run_output_window window = {.run_id = event->run_id, .stream = event->stream};
    uint32_t skip = 0;
    plan(stream, event, &window);
    name_chunks(stream, locate(stream, window.first, &skip), &read);
    run_output_emit_read(out, &read);
}

void run_output_on_wanted(const ev_view *view, const ev_head *head, const run_output_wanted *event, ev_out *out) {
    const run_output_log *log;
    (void)head;
    if (!run_output_stream_ok(event->stream)) return;
    log = run_output_find(run_output_read_index(view), event->run_id);
    if (log == NULL) {
        send_answer(view, event, out);
        return;
    }
    send_read(&log->streams[event->stream - 1u], event, out);
}

void run_output_on_read(const ev_view *view, const ev_head *head, const run_output_read *event, ev_out *out) {
    run_output_wanted asked = {.run_id = event->run_id, .first = event->first, .count = event->count,
                               .stream = event->stream, .from_end = event->from_end};
    (void)head;
    if (!run_output_stream_ok(event->stream)) return;
    send_answer(view, &asked, out);
}
