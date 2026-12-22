#include <stddef.h>
#include <string.h>

#include "systems/factory_work/task/task_ask/src/task_ask_glue.h"

static void task_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    task_ask_on_call_asked(view, head, &event, out);
}

static void task_ask_thunk_caller_ask(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    caller_ask event;
    memcpy(&event, payload, sizeof event);
    task_ask_on_caller_ask(view, head, &event, out);
}

static const ev_emit task_ask_call_asked_emits[] = {
    {.kind = TASK_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = TASK_ASKED, .most = 1, .entry = &task_asked_entry},
};

static const ev_emit task_ask_caller_ask_emits[] = {
    {.kind = TASK_CALLER_KNOWN, .most = 1, .entry = &caller_known_entry},
    {.kind = TASK_CALLER_REFUSED, .most = 1, .entry = &caller_refused_entry},
};

static const ev_handler task_ask_handlers[] = {
    {.kind = TASK_CALL_ASKED,
     .least = sizeof(call_request),
     .entry = &call_asked_entry,
     .handle = task_ask_thunk_call_asked,
     .emits = task_ask_call_asked_emits,
     .emit_count = sizeof task_ask_call_asked_emits / sizeof task_ask_call_asked_emits[0]},
    {.kind = TASK_CALLER_ASK,
     .least = sizeof(caller_ask),
     .entry = &caller_ask_entry,
     .handle = task_ask_thunk_caller_ask,
     .emits = task_ask_caller_ask_emits,
     .emit_count = sizeof task_ask_caller_ask_emits / sizeof task_ask_caller_ask_emits[0]},
};

const ev_module task_ask_module = {
    .name = "task.ask",
    .handlers = task_ask_handlers,
    .handler_count = sizeof task_ask_handlers / sizeof task_ask_handlers[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(task_ask_scratch),
};

unsigned char *task_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, TASK_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *task_ask_emit_task_asked(ev_out *out, const task_asked *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, TASK_ASKED, TASK_ASKED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *task_ask_emit_caller_known(ev_out *out, const caller_known *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, TASK_CALLER_KNOWN, CALLER_KNOWN_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *task_ask_emit_caller_refused(ev_out *out, const caller_refused *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, TASK_CALLER_REFUSED, CALLER_REFUSED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
