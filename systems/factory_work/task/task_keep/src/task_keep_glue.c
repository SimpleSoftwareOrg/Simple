#include <stddef.h>
#include <string.h>

#include "systems/factory_work/task/task_keep/src/task_keep_glue.h"

static void task_keep_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    task_keep_on_call_asked(view, head, &event, out);
}

static void task_keep_thunk_task_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    task_asked event;
    memcpy(&event, payload, sizeof event);
    task_keep_on_task_asked(view, head, &event, out);
}

static void task_keep_book_thunk_created(void *state, const ev_head *head, const unsigned char *payload) {
    task_created event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    task_keep_book_on_created(state, head, &event, tail);
}

static void task_keep_book_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    task_refused event;
    memcpy(&event, payload, sizeof event);
    task_keep_book_on_refused(state, head, &event);
}

static void task_keep_waits_thunk_call_asked(void *state, const ev_head *head, const unsigned char *payload) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    task_keep_waits_on_call_asked(state, head, &event);
}

static const ev_emit task_keep_call_asked_emits[] = {
    {.kind = TASK_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit task_keep_task_asked_emits[] = {
    {.kind = TASK_CREATED, .most = 1, .entry = &task_created_entry},
    {.kind = TASK_REFUSED, .most = 1, .entry = &task_refused_entry},
    {.kind = TASK_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler task_keep_handlers[] = {
    {.kind = TASK_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = task_keep_thunk_call_asked, .emits = task_keep_call_asked_emits,
     .emit_count = sizeof task_keep_call_asked_emits / sizeof task_keep_call_asked_emits[0]},
    {.kind = TASK_ASKED, .least = sizeof(task_asked), .entry = &task_asked_entry,
     .handle = task_keep_thunk_task_asked, .emits = task_keep_task_asked_emits,
     .emit_count = sizeof task_keep_task_asked_emits / sizeof task_keep_task_asked_emits[0]},
};

static const ev_fold task_keep_book_folds[] = {
    {.kind = TASK_CREATED, .least = sizeof(task_created), .entry = &task_created_entry,
     .fold = task_keep_book_thunk_created},
    {.kind = TASK_REFUSED, .least = sizeof(task_refused), .entry = &task_refused_entry,
     .fold = task_keep_book_thunk_refused},
};

static const ev_fold task_keep_waits_folds[] = {
    {.kind = TASK_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .fold = task_keep_waits_thunk_call_asked},
};

static const ev_selector task_keep_selectors[] = {
    {.name = "task.book", .offset = offsetof(task_keep_state, book), .bytes = sizeof(task_book),
     .folds = task_keep_book_folds, .fold_count = sizeof task_keep_book_folds / sizeof task_keep_book_folds[0]},
    {.name = "task.waits", .offset = offsetof(task_keep_state, waits), .bytes = sizeof(task_waits),
     .folds = task_keep_waits_folds, .fold_count = sizeof task_keep_waits_folds / sizeof task_keep_waits_folds[0]},
};

static const ev_read task_keep_reads[] = {
    {.selector = "task.book", .bytes = sizeof(task_book)},
    {.selector = "task.waits", .bytes = sizeof(task_waits)},
};

const ev_module task_keep_module = {
    .name = "task.keep",
    .handlers = task_keep_handlers,
    .handler_count = sizeof task_keep_handlers / sizeof task_keep_handlers[0],
    .reads = task_keep_reads,
    .read_count = sizeof task_keep_reads / sizeof task_keep_reads[0],
    .selectors = task_keep_selectors,
    .selector_count = sizeof task_keep_selectors / sizeof task_keep_selectors[0],
    .state_bytes = sizeof(task_keep_state),
};

const task_book *task_keep_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(task_book));
}

const task_waits *task_keep_read_waits(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(task_waits));
}

unsigned char *task_keep_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, TASK_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *task_keep_emit_task_created(ev_out *out, const task_created *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, TASK_CREATED, TASK_CREATED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool task_keep_emit_task_refused(ev_out *out, const task_refused *event) {
    unsigned char *payload = ev_reserve(out, TASK_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
