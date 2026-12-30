#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/landing/hands/src/hands_part.h"

enum { PROGRAM_BYTES = 12, MOST_START_TAIL = PROGRAM_BYTES + HANDS_NAME_BYTES, MICROS_IN_MS = 1000 };

static const char fit_program[] = "landing-fit";
static const char move_program[] = "landing-move";

bool hands_begin(hands_step *step, const ev_view *view, const ev_head *head, ev_out *out) {
    uint32_t bytes = 0;
    const hands_book *book = hands_read_book(view);
    hands_scratch *scratch = ev_scratch(out, &bytes);
    if (book == NULL || scratch == NULL || bytes < sizeof *scratch) return false;
    memcpy(&scratch->after, &book->desk, sizeof scratch->after);
    *step = (hands_step){.view = view, .head = head, .out = out, .scratch = scratch, .after = &scratch->after, .book = book};
    return true;
}

static uint32_t send_parts(const hands_step *step, uint64_t stream, core_str_t text) {
    uint32_t parts = 0;
    for (size_t offset = 0; offset < text.len; offset += IO_BLOB_PART_MAX) {
        size_t rest = text.len - offset;
        io_blob_part part = {.starts = step->after->starts, .stream = stream, .index = parts,
                             .bytes = rest < IO_BLOB_PART_MAX ? rest & UINT32_MAX : IO_BLOB_PART_MAX};
        unsigned char *place = hands_emit_blob_part(step->out, &part, part.bytes);
        if (place == NULL) return 0;
        memcpy(place, text.ptr + offset, part.bytes);
        ev_commit(step->out);
        parts++;
    }
    return parts;
}

void hands_send_text(const hands_step *step, const hands_order *row, core_str_t text) {
    io_blob_close close = {.starts = step->after->starts, .stream = row->order, .bytes = text.len};
    close.parts = send_parts(step, row->order, text);
    if (close.parts == 0 || !hands_emit_blob_close(step->out, &close)) return;
    hands_desk_on_blob_close(step->after, step->head, &close);
}

typedef struct start_text {
    unsigned char bytes[MOST_START_TAIL];
    uint32_t used;
} start_text;

static void put(start_text *text, const char *from, size_t count) {
    uint32_t added = 0;
    if (count > sizeof text->bytes - text->used || !core_narrow_u32(count, &added)) return;
    memcpy(text->bytes + text->used, from, count);
    text->used += added;
}

static void start(const hands_step *step, const hands_order *row) {
    bool moves = row->form == HANDS_MOVE;
    char name[HANDS_NAME_BYTES];
    start_text text = {.used = 0};
    if (hands_settings(step->view, row->project) == NULL) return;
    put(&text, moves ? move_program : fit_program, moves ? sizeof move_program - 1 : sizeof fit_program - 1);
    proc_start_wanted event = {.starts = step->after->starts, .run_id = hands_run_id(row), .corr_id = row->order, .deadline_us = INT64_MIN,
                               .wall_limit_ms = moves ? HANDS_MOVE_MOST_MS : HANDS_FIT_MOST_MS, .arg_count = 1,
                               .program_bytes = core_at_most_u16(text.used, MOST_START_TAIL),
                               .stream_mask = PROC_STREAM_STDOUT | PROC_STREAM_STDERR};
    put(&text, hands_hex(name, row->digest, LANDING_DIGEST_BYTES).ptr, sizeof name);
    event.args_bytes = text.used - event.program_bytes;
    unsigned char *place = hands_emit_start_wanted(step->out, &event, text.used);
    if (place == NULL) return;
    memcpy(place, text.bytes, text.used);
    ev_commit(step->out);
    hands_desk_on_start_wanted(step->after, step->head, &event);
}

void hands_start_next(const hands_step *step, uint32_t project) {
    const hands_order *row = hands_next(step->after, project, step->head->time_us);
    if (row != NULL) start(step, row);
}

static uint8_t code_of(int32_t exit_code) {
    uint8_t code = UINT8_MAX;
    if (exit_code >= 0 && exit_code < UINT8_MAX && core_narrow_u8((uint64_t)exit_code, &code)) return code;
    return UINT8_MAX;
}

void hands_end_run(const hands_step *step, const hands_end *end) {
    const hands_order *row = hands_row_of_run(step->after, end->run_id);
    if (row == NULL) return;
    uint64_t ran_ms = end->ran_us / MICROS_IN_MS;
    bool ended = end->how == LANDING_RUN_ENDED;
    bool torn = end->cut != 0 || end->chunks != row->chunks || row->chunks > 1;
    landing_run_over event = {.order = row->order, .output_bytes = row->output_bytes, .try = row->tries, .how = end->how, .cut = torn ? 1 : 0,
                              .ran_ms = ran_ms < UINT32_MAX ? ran_ms & UINT32_MAX : UINT32_MAX};
    if (ended) event.exit_code = code_of(end->exit_code);
    memcpy(event.order_digest, row->digest, sizeof event.order_digest);
    memcpy(event.output, row->output, sizeof event.output);
    if (hands_emit_run_over(step->out, &event)) hands_desk_on_run_over(step->after, step->head, &event);
}

void hands_say_fitted(const hands_step *step, const landing_fitted *event, ev_bytes tail) {
    unsigned char *place = hands_emit_fitted(step->out, event, tail.len);
    if (place == NULL) return;
    if (tail.len != 0) memcpy(place, tail.bytes, tail.len);
    ev_commit(step->out);
    hands_desk_on_fitted(step->after, step->head, event);
}

void hands_say_said(const hands_step *step, const landing_said *event) {
    if (hands_emit_said(step->out, event)) hands_desk_on_said(step->after, step->head, event);
}

void hands_wake_later(const hands_step *step) {
    clockwake_after_step(step->out, ev_view_kind(step->view, HANDS_BIND_CLOCK_WAKE), hands_need(step->after, step->head->time_us),
                               step->book->desk.wake_s);
}
