#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

typedef struct run_screen_room {
    core_buf_t buf;
    json_writer_t writer;
} run_screen_room;

typedef struct run_screen_plan {
    uint64_t from;
    bool clear;
} run_screen_plan;

typedef struct run_screen_walk {
    uint64_t next;
    uint32_t offset;
    uint32_t shown;
} run_screen_walk;

static void run_screen_pair(json_writer_t *writer, const char *key, const char *value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, core_str_from_cstr(value));
}

static void run_screen_head(json_writer_t *writer, bool clear) {
    json_w_begin_object(writer);
    run_screen_pair(writer, "version", "1.0");
    json_w_key(writer, core_str_from_cstr("juiAppendLog"));
    json_w_begin_object(writer);
    run_screen_pair(writer, "surfaceId", "run");
    run_screen_pair(writer, "componentId", "run_log");
    if (clear) {
        json_w_key(writer, core_str_from_cstr("clear"));
        json_w_bool(writer, true);
    }
    json_w_key(writer, core_str_from_cstr("lines"));
    json_w_begin_array(writer);
}

static void run_screen_close(run_screen_room *room) {
    json_w_end_array(&room->writer);
    json_w_end_object(&room->writer);
    json_w_end_object(&room->writer);
    core_buf_put_char(&room->buf, '\n');
}

static uint32_t run_screen_limit(const run_screen_out *sink) {
    uint32_t limit = sink->cap - 1u;
    if (sink->room < limit) limit = sink->room;
    if (RUN_SCREEN_APPEND_MAX < limit) limit = RUN_SCREEN_APPEND_MAX;
    return limit;
}

static bool run_screen_fits(const run_screen_room *room, uint32_t limit) {
    if (core_buf_overflow(&room->buf) || !json_w_ok(&room->writer)) return false;
    return core_buf_len(&room->buf) + RUN_SCREEN_TAIL_BYTES <= limit;
}

static uint32_t run_screen_line(const run_view *screen, uint32_t offset, core_str_t *line) {
    const char *start = screen->text + offset;
    uint32_t left = screen->text_bytes - offset;
    const char *end = memchr(start, '\n', left);
    uint32_t len = left;
    if (end != NULL) len = (size_t)(end - start) & UINT32_MAX;
    *line = (core_str_t){start, len};
    return end == NULL ? left : len + 1u;
}

static uint32_t run_screen_offset(const run_view *screen, uint64_t from) {
    uint32_t offset = 0;
    core_str_t line;
    for (uint64_t index = screen->log_first; index < from && offset < screen->text_bytes; index++) {
        offset += run_screen_line(screen, offset, &line);
    }
    return offset;
}

static void run_screen_pieces(json_writer_t *writer, core_str_t line) {
    core_str_t rest = line;
    while (rest.len > RUN_SCREEN_PIECE_MAX) {
        size_t cut = RUN_SCREEN_PIECE_MAX;
        while (cut > 1u && run_screen_inside(rest, cut)) cut--;
        json_w_string(writer, (core_str_t){rest.ptr, cut});
        rest = (core_str_t){rest.ptr + cut, rest.len - cut};
    }
    json_w_string(writer, rest);
}

static bool run_screen_take(run_screen_room *room, core_str_t line, uint32_t limit, bool *shown) {
    run_screen_room saved = *room;
    run_screen_pieces(&room->writer, line);
    *shown = false;
    if (core_buf_overflow(&room->buf) || (json_w_ok(&room->writer) && !run_screen_fits(room, limit))) {
        *room = saved;
        return false;
    }
    if (json_w_ok(&room->writer)) *shown = true;
    else *room = saved;
    return true;
}

static void run_screen_lines(const run_view *screen, run_screen_room *room, run_screen_walk *walk, uint32_t limit) {
    uint64_t end = run_screen_log_end(screen);
    bool shown = false;
    core_str_t line;
    uint32_t step;
    while (walk->next < end && walk->offset < screen->text_bytes) {
        step = run_screen_line(screen, walk->offset, &line);
        if (!run_screen_take(room, line, limit, &shown)) return;
        if (shown) walk->shown++;
        walk->next++;
        walk->offset += step;
    }
}

static void run_screen_move(const run_view *screen, run_screen_cursor *cursor, uint64_t next, uint32_t shown) {
    if (cursor->run_id != screen->run_id) cursor->dirty = 0;
    cursor->run_id = screen->run_id;
    cursor->sent_end = next;
    if (shown > 0u) cursor->dirty = 1;
}

static run_screen_plan run_screen_plan_of(const run_view *screen, const run_screen_cursor *cursor) {
    run_screen_plan plan = {.from = screen->log_first, .clear = false};
    if (cursor->run_id != screen->run_id) {
        plan.clear = cursor->dirty != 0u;
        return plan;
    }
    if (cursor->sent_end > plan.from) plan.from = cursor->sent_end;
    return plan;
}

static run_screen_said run_screen_write(const run_view *screen, run_screen_cursor *cursor, run_screen_out *sink,
                                        const run_screen_plan *plan) {
    run_screen_room room;
    uint32_t limit = run_screen_limit(sink);
    run_screen_walk walk = {.next = plan->from, .offset = run_screen_offset(screen, plan->from), .shown = 0};
    (void)core_buf_init(&room.buf, sink->bytes, sink->cap);
    (void)json_w_init(&room.writer, &room.buf);
    run_screen_head(&room.writer, plan->clear);
    if (!run_screen_fits(&room, limit)) return RUN_SCREEN_SAID_ROOM;
    run_screen_lines(screen, &room, &walk, limit);
    if (walk.next == plan->from && !plan->clear) return RUN_SCREEN_SAID_ROOM;
    run_screen_close(&room);
    if (core_buf_overflow(&room.buf) || !json_w_done(&room.writer)) return RUN_SCREEN_SAID_ROOM;
    sink->len = core_buf_len(&room.buf) & UINT32_MAX;
    run_screen_move(screen, cursor, walk.next, walk.shown);
    return RUN_SCREEN_SAID_UNIT;
}

run_screen_said run_screen_append(const run_view *screen, run_screen_cursor *cursor, run_screen_out *sink) {
    run_screen_plan plan;
    if (sink != NULL) sink->len = 0;
    if (screen == NULL || cursor == NULL || sink == NULL || sink->bytes == NULL || sink->cap == 0u) return RUN_SCREEN_SAID_NONE;
    plan = run_screen_plan_of(screen, cursor);
    if (plan.clear || plan.from < run_screen_log_end(screen)) return run_screen_write(screen, cursor, sink, &plan);
    run_screen_move(screen, cursor, plan.from, 0u);
    return RUN_SCREEN_SAID_NONE;
}

void run_screen_forget(run_screen_cursor *cursor) {
    if (cursor != NULL) memset(cursor, 0, sizeof *cursor);
}
