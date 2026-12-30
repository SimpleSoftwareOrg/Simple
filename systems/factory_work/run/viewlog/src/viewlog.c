#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/viewlog/src/viewlog_piece.h"
#include "systems/factory_work/run/viewlog/viewlog.h"

typedef struct viewlog_room {
    core_buf_t buf;
    json_writer_t writer;
    bool plain;
} viewlog_room;

typedef struct viewlog_plan {
    uint64_t from;
    bool clear;
} viewlog_plan;

typedef struct viewlog_walk {
    uint64_t next;
    uint32_t offset;
    uint32_t shown;
} viewlog_walk;

static void viewlog_pair(json_writer_t *writer, const char *key, const char *value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, core_str_from_cstr(value));
}

static void viewlog_head(json_writer_t *writer, bool clear) {
    json_w_begin_object(writer);
    viewlog_pair(writer, "version", "1.0");
    json_w_key(writer, core_str_from_cstr("juiAppendLog"));
    json_w_begin_object(writer);
    viewlog_pair(writer, "surfaceId", "run");
    viewlog_pair(writer, "componentId", "run_log");
    if (clear) {
        json_w_key(writer, core_str_from_cstr("clear"));
        json_w_bool(writer, true);
    }
    json_w_key(writer, core_str_from_cstr("lines"));
    json_w_begin_array(writer);
}

static void viewlog_close(viewlog_room *room) {
    json_w_end_array(&room->writer);
    json_w_end_object(&room->writer);
    json_w_end_object(&room->writer);
    core_buf_put_char(&room->buf, '\n');
}

static uint32_t viewlog_limit(const viewlog_out *sink) {
    uint32_t limit = sink->cap - 1u;
    if (sink->room < limit) limit = sink->room;
    if (VIEWLOG_APPEND_MAX < limit) limit = VIEWLOG_APPEND_MAX;
    return limit;
}

static bool viewlog_fits(const viewlog_room *room, uint32_t limit) {
    if (core_buf_overflow(&room->buf) || !json_w_ok(&room->writer)) return false;
    return core_buf_len(&room->buf) + VIEWLOG_TAIL_BYTES <= limit;
}

static uint32_t viewlog_line(const viewlog_text *viewlog, uint32_t offset, core_str_t *line) {
    const char *start = viewlog->text + offset;
    uint32_t left = viewlog->bytes - offset;
    const char *end = memchr(start, '\n', left);
    uint32_t len = left;
    if (end != NULL) len = core_at_most_u32((size_t)(end - start), left);
    *line = (core_str_t){start, len};
    return end == NULL ? left : len + 1u;
}

static uint32_t viewlog_offset(const viewlog_text *viewlog, uint64_t from) {
    uint32_t offset = 0;
    core_str_t line;
    for (uint64_t index = viewlog->first; index < from && offset < viewlog->bytes; index++) {
        offset += viewlog_line(viewlog, offset, &line);
    }
    return offset;
}

static bool viewlog_is_count(const viewlog_room *room, core_str_t line) {
    return !room->plain && core_str_starts_with(line, core_str_from_cstr("step done ("));
}

typedef struct viewlog_mark {
    core_buf_t buf;
    unsigned char flag;
    bool root_done;
    bool failed;
} viewlog_mark;

static viewlog_mark viewlog_save(const viewlog_room *room) {
    size_t depth = room->writer.depth;
    unsigned char flag = depth > 0u ? room->writer.flags[depth - 1u] : 0u;
    return (viewlog_mark){.buf = room->buf, .flag = flag, .root_done = room->writer.root_done, .failed = room->writer.failed};
}

static void viewlog_restore(viewlog_room *room, const viewlog_mark *mark) {
    room->buf = mark->buf;
    if (room->buf.len < room->buf.cap) room->buf.data[room->buf.len] = '\0';
    if (room->writer.depth > 0u) room->writer.flags[room->writer.depth - 1u] = mark->flag;
    room->writer.root_done = mark->root_done;
    room->writer.failed = mark->failed;
}

static bool viewlog_take(viewlog_room *room, core_str_t line, uint32_t limit, bool *shown) {
    viewlog_mark saved = viewlog_save(room);
    *shown = false;
    if (viewlog_is_count(room, line)) return true;
    if (room->plain) json_w_string(&room->writer, line);
    else viewlog_pieces(&room->writer, line);
    if (core_buf_overflow(&room->buf) || (json_w_ok(&room->writer) && !viewlog_fits(room, limit))) {
        viewlog_restore(room, &saved);
        return false;
    }
    if (json_w_ok(&room->writer)) *shown = true;
    else viewlog_restore(room, &saved);
    return true;
}

static void viewlog_lines(const viewlog_text *viewlog, viewlog_room *room, viewlog_walk *walk, uint32_t limit) {
    uint64_t end = viewlog->end;
    bool shown = false;
    core_str_t line;
    uint32_t step;
    while (walk->next < end && walk->offset < viewlog->bytes) {
        step = viewlog_line(viewlog, walk->offset, &line);
        if (!viewlog_take(room, line, limit, &shown)) return;
        if (shown) walk->shown++;
        walk->next++;
        walk->offset += step;
    }
}

static void viewlog_move(const viewlog_text *viewlog, viewlog_cursor *cursor, uint64_t next, uint32_t shown) {
    if (cursor->key != viewlog->key) cursor->dirty = 0;
    cursor->key = viewlog->key;
    cursor->sent_end = next;
    if (shown > 0u) cursor->dirty = 1;
}

static viewlog_plan viewlog_plan_of(const viewlog_text *viewlog, const viewlog_cursor *cursor) {
    viewlog_plan plan = {.from = viewlog->first, .clear = false};
    if (cursor->key != viewlog->key) {
        plan.clear = cursor->dirty != 0u;
        return plan;
    }
    if (cursor->sent_end > plan.from) plan.from = cursor->sent_end;
    return plan;
}

static bool viewlog_is_quiet(const viewlog_text *viewlog, const viewlog_plan *plan, const viewlog_walk *walk) {
    return walk->shown == 0u && !plan->clear && walk->next == viewlog->end;
}

static viewlog_said viewlog_write(const viewlog_text *viewlog, viewlog_cursor *cursor, viewlog_out *sink,
                                  const viewlog_plan *plan) {
    viewlog_room room = {.plain = viewlog->plain};
    uint32_t limit = viewlog_limit(sink);
    viewlog_walk walk = {.next = plan->from, .offset = viewlog_offset(viewlog, plan->from), .shown = 0};
    core_buf_start(&room.buf, sink->bytes, sink->cap);
    json_w_start(&room.writer, &room.buf);
    viewlog_head(&room.writer, plan->clear);
    if (!viewlog_fits(&room, limit)) return VIEWLOG_SAID_ROOM;
    viewlog_lines(viewlog, &room, &walk, limit);
    if (walk.next == plan->from && !plan->clear) return VIEWLOG_SAID_ROOM;
    if (viewlog_is_quiet(viewlog, plan, &walk)) {
        viewlog_move(viewlog, cursor, walk.next, 0u);
        return VIEWLOG_SAID_NONE;
    }
    viewlog_close(&room);
    if (core_buf_overflow(&room.buf) || !json_w_done(&room.writer)) return VIEWLOG_SAID_ROOM;
    sink->len = core_at_most_u32(core_buf_len(&room.buf), sink->cap);
    viewlog_move(viewlog, cursor, walk.next, walk.shown);
    return VIEWLOG_SAID_UNIT;
}

viewlog_said viewlog_append(const viewlog_text *viewlog, viewlog_cursor *cursor, viewlog_out *sink) {
    viewlog_plan plan;
    if (sink != NULL) sink->len = 0;
    if (viewlog == NULL || cursor == NULL || sink == NULL || sink->bytes == NULL || sink->cap == 0u) return VIEWLOG_SAID_NONE;
    plan = viewlog_plan_of(viewlog, cursor);
    if (plan.clear || plan.from < viewlog->end) return viewlog_write(viewlog, cursor, sink, &plan);
    viewlog_move(viewlog, cursor, plan.from, 0u);
    return VIEWLOG_SAID_NONE;
}

void viewlog_forget(viewlog_cursor *cursor) {
    if (cursor != NULL) memset(cursor, 0, sizeof *cursor);
}
