#include <stdint.h>
#include <string.h>

#include "lib/rt/evtake/tests/evtake_app.h"

static void emit_reply(ev_out *out, uint64_t key, uint32_t number) {
    evtake_desk_reply reply = {.key = key, .total = number};
    unsigned char *place = ev_reserve(out, EVTAKE_DESK_REPLY, sizeof reply);
    if (place == NULL) return;
    memcpy(place, &reply, sizeof reply);
    ev_commit(out);
}

static void binder_on_batch(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evtake_desk_batch batch;
    (void)view;
    (void)head;
    memcpy(&batch, payload, sizeof batch);
    for (uint32_t number = 0; number < batch.lines; number++) {
        evtake_desk_batch line = {.key = batch.key, .lines = number,
                                  .replies = (batch.replies + number) % (EVTAKE_LINE_REPLIES + 1u)};
        unsigned char *place = ev_reserve(out, EVTAKE_DESK_LINE, sizeof line);
        if (place == NULL) return;
        memcpy(place, &line, sizeof line);
        ev_commit(out);
    }
}

static void binder_on_line(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evtake_desk_batch line;
    (void)view;
    (void)head;
    memcpy(&line, payload, sizeof line);
    for (uint32_t number = 0; number < line.replies; number++) emit_reply(out, line.key, number);
}

static void echo_on_line(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evtake_desk_batch line;
    (void)view;
    (void)head;
    memcpy(&line, payload, sizeof line);
    if (line.key % 2u == 1u) emit_reply(out, line.key, line.lines);
}

static const ev_emit batch_emits[] = {
    {.kind = EVTAKE_DESK_LINE, .most = EVTAKE_BATCH_LINES, .entry = &evtake_desk_line_entry},
};

static const ev_emit line_emits[] = {
    {.kind = EVTAKE_DESK_REPLY, .most = EVTAKE_LINE_REPLIES, .entry = &evtake_desk_reply_entry},
};

static const ev_emit echo_emits[] = {
    {.kind = EVTAKE_DESK_REPLY, .most = 1, .entry = &evtake_desk_reply_entry},
};

static const ev_handler binder_handlers[] = {
    {.kind = EVTAKE_DESK_BATCH, .least = sizeof(evtake_desk_batch), .entry = &evtake_desk_batch_entry,
     .handle = binder_on_batch, .emits = batch_emits, .emit_count = 1},
    {.kind = EVTAKE_DESK_LINE, .least = sizeof(evtake_desk_batch), .entry = &evtake_desk_line_entry,
     .handle = binder_on_line, .emits = line_emits, .emit_count = 1},
};

static const ev_handler echo_handlers[] = {
    {.kind = EVTAKE_DESK_LINE, .least = sizeof(evtake_desk_batch), .entry = &evtake_desk_line_entry,
     .handle = echo_on_line, .emits = echo_emits, .emit_count = 1},
};

const ev_module evtake_desk_binder_module = {.name = "desk.binder", .handlers = binder_handlers, .handler_count = 2};

const ev_module evtake_desk_echo_module = {.name = "desk.echo", .handlers = echo_handlers, .handler_count = 1};
