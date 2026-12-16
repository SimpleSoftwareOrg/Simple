#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_export/src/cases_export_glue.h"

static void cases_export_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    cases_export_on_call_asked(view, head, &event, out);
}

static void cases_export_thunk_written(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    export_written event;
    memcpy(&event, payload, sizeof event);
    cases_export_on_written(view, head, &event, out);
}

static void cases_export_thunk_rights_changed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    cases_rights_changed event;
    memcpy(&event, payload, sizeof event);
    cases_export_on_rights_changed(view, head, &event, out);
}

static void cases_export_thunk_erased(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    cases_erased event;
    memcpy(&event, payload, sizeof event);
    cases_export_on_erased(view, head, &event, out);
}

static void cases_export_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    cases_export_on_tick(view, head, &event, out);
}

static void cases_export_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    cases_export_book_on_started(state, head, &event);
}

static void cases_export_book_thunk_write(void *state, const ev_head *head, const unsigned char *payload) {
    export_write event;
    memcpy(&event, payload, sizeof event);
    cases_export_book_on_write(state, head, &event);
}

static void cases_export_book_thunk_written(void *state, const ev_head *head, const unsigned char *payload) {
    export_written event;
    memcpy(&event, payload, sizeof event);
    cases_export_book_on_written(state, head, &event);
}

static void cases_export_book_thunk_drop(void *state, const ev_head *head, const unsigned char *payload) {
    export_drop event;
    memcpy(&event, payload, sizeof event);
    cases_export_book_on_drop(state, head, &event);
}

static void cases_export_book_thunk_erased(void *state, const ev_head *head, const unsigned char *payload) {
    cases_erased event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    cases_export_book_on_erased(state, head, &event, tail);
}

static const ev_emit cases_export_call_asked_emits[] = {
    {.kind = CASES_EXPORT_DROP, .most = 1, .entry = &export_drop_entry},
    {.kind = CASES_EXPORT_WRITE, .most = 1, .entry = &export_write_entry},
    {.kind = CASES_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = CASES_VIEWED, .most = 1, .entry = &cases_viewed_entry},
};

static const ev_emit cases_export_written_emits[] = {
    {.kind = CASES_EXPORT_DROP, .most = 1, .entry = &export_drop_entry},
    {.kind = CASES_EXPORTED, .most = 1, .entry = &cases_exported_entry},
};

static const ev_emit cases_export_rights_changed_emits[] = {
    {.kind = CASES_EXPORT_DROP, .most = CASES_EXPORT_ROWS, .entry = &export_drop_entry},
};

static const ev_emit cases_export_erased_emits[] = {
    {.kind = CASES_EXPORT_DROP, .most = CASES_EXPORT_ROWS, .entry = &export_drop_entry},
};

static const ev_emit cases_export_tick_emits[] = {
    {.kind = CASES_EXPORT_DROP, .most = CASES_EXPORT_ROWS, .entry = &export_drop_entry},
};

static const ev_handler cases_export_handlers[] = {
    {.kind = CASES_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = cases_export_thunk_call_asked,
     .emits = cases_export_call_asked_emits, .emit_count = sizeof cases_export_call_asked_emits / sizeof cases_export_call_asked_emits[0]},
    {.kind = CASES_EXPORT_WRITTEN, .least = sizeof(export_written), .entry = &export_written_entry, .handle = cases_export_thunk_written,
     .emits = cases_export_written_emits, .emit_count = sizeof cases_export_written_emits / sizeof cases_export_written_emits[0]},
    {.kind = CASES_RIGHTS_CHANGED, .least = sizeof(cases_rights_changed), .entry = &cases_rights_changed_entry, .handle = cases_export_thunk_rights_changed,
     .emits = cases_export_rights_changed_emits, .emit_count = sizeof cases_export_rights_changed_emits / sizeof cases_export_rights_changed_emits[0]},
    {.kind = CASES_ERASED, .least = sizeof(cases_erased), .entry = &cases_erased_entry, .handle = cases_export_thunk_erased,
     .emits = cases_export_erased_emits, .emit_count = sizeof cases_export_erased_emits / sizeof cases_export_erased_emits[0]},
    {.kind = CASES_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = cases_export_thunk_tick,
     .emits = cases_export_tick_emits, .emit_count = sizeof cases_export_tick_emits / sizeof cases_export_tick_emits[0]},
};

static const ev_fold cases_export_book_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = cases_export_book_thunk_started},
    {.kind = CASES_EXPORT_WRITE, .least = sizeof(export_write), .entry = &export_write_entry, .fold = cases_export_book_thunk_write},
    {.kind = CASES_EXPORT_WRITTEN, .least = sizeof(export_written), .entry = &export_written_entry, .fold = cases_export_book_thunk_written},
    {.kind = CASES_EXPORT_DROP, .least = sizeof(export_drop), .entry = &export_drop_entry, .fold = cases_export_book_thunk_drop},
    {.kind = CASES_ERASED, .least = sizeof(cases_erased), .entry = &cases_erased_entry, .fold = cases_export_book_thunk_erased},
};

static const ev_selector cases_export_selectors[] = {
    {.name = "cases.exports", .offset = offsetof(cases_export_state, book), .bytes = sizeof(cases_export_book),
     .folds = cases_export_book_folds, .fold_count = sizeof cases_export_book_folds / sizeof cases_export_book_folds[0]},
};

static const ev_read cases_export_reads[] = {
    {.selector = "house.roles", .bytes = sizeof(house_roles_book)},
    {.selector = "cases.book", .bytes = sizeof(cases_book)},
    {.selector = "cases.exports", .bytes = sizeof(cases_export_book)},
};

const ev_module cases_export_module = {
    .name = "cases.export",
    .handlers = cases_export_handlers,
    .handler_count = sizeof cases_export_handlers / sizeof cases_export_handlers[0],
    .reads = cases_export_reads,
    .read_count = sizeof cases_export_reads / sizeof cases_export_reads[0],
    .selectors = cases_export_selectors,
    .selector_count = sizeof cases_export_selectors / sizeof cases_export_selectors[0],
    .state_bytes = sizeof(cases_export_state),
    .scratch_bytes = sizeof(cases_export_scratch),
};

bool cases_export_emit_write(ev_out *out, const export_write *event) {
    unsigned char *payload = ev_reserve(out, CASES_EXPORT_WRITE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_export_emit_drop(ev_out *out, const export_drop *event) {
    unsigned char *payload = ev_reserve(out, CASES_EXPORT_DROP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_export_emit_exported(ev_out *out, const cases_exported *event) {
    unsigned char *payload = ev_reserve(out, CASES_EXPORTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cases_export_emit_viewed(ev_out *out, const cases_viewed *event) {
    unsigned char *payload = ev_reserve(out, CASES_VIEWED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *cases_export_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const house_roles_book *cases_export_read_roles(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(house_roles_book));
}

const cases_book *cases_export_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(cases_book));
}

const cases_export_book *cases_export_read_exports(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(cases_export_book));
}
