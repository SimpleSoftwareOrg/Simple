#include <stddef.h>
#include <string.h>

#include "lib/mod/notice/keep/src/keep_glue.h"

static void keep_thunk_raise(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notice_raise event;
    memcpy(&event, payload, sizeof event);
    keep_on_raise(view, head, &event, out);
}

static void keep_thunk_over(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notice_over event;
    memcpy(&event, payload, sizeof event);
    keep_on_over(view, head, &event, out);
}

static void keep_book_thunk_kept(void *state, const ev_head *head, const unsigned char *payload) {
    notice_kept event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    keep_book_on_kept(state, head, &event, tail);
}

static void keep_book_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    notice_closed event;
    memcpy(&event, payload, sizeof event);
    keep_book_on_closed(state, head, &event);
}

static void keep_book_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    notice_answered event;
    memcpy(&event, payload, sizeof event);
    keep_book_on_answered(state, head, &event);
}

static void keep_book_thunk_handed(void *state, const ev_head *head, const unsigned char *payload) {
    notice_handed event;
    memcpy(&event, payload, sizeof event);
    keep_book_on_handed(state, head, &event);
}

static void keep_book_thunk_later(void *state, const ev_head *head, const unsigned char *payload) {
    notice_later event;
    memcpy(&event, payload, sizeof event);
    keep_book_on_later(state, head, &event);
}

static void keep_heard_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notice_raise event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    keep_heard_on_raise(state, head, &event, tail);
}

static void keep_heard_thunk_over(void *state, const ev_head *head, const unsigned char *payload) {
    notice_over event;
    memcpy(&event, payload, sizeof event);
    keep_heard_on_over(state, head, &event);
}

static void keep_heard_thunk_kept(void *state, const ev_head *head, const unsigned char *payload) {
    notice_kept event;
    memcpy(&event, payload, sizeof event);
    keep_heard_on_kept(state, head, &event);
}

static void keep_heard_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    notice_closed event;
    memcpy(&event, payload, sizeof event);
    keep_heard_on_closed(state, head, &event);
}

static void keep_heard_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    notice_refused event;
    memcpy(&event, payload, sizeof event);
    keep_heard_on_refused(state, head, &event);
}

static void keep_heard_thunk_step_refused(void *state, const ev_head *head, const unsigned char *payload) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    keep_heard_on_step_refused(state, head, &event);
}

static const ev_entry *const keep_slots[] = {&notice_raise_entry,   &notice_over_entry,     &notice_kept_entry,   &notice_closed_entry,
                                                    &notice_refused_entry, &notice_answered_entry, &notice_handed_entry, &notice_later_entry};

static const ev_emit keep_raise_emits[] = {
    {.kind = KEEP_SLOT_KEPT, .most = 2, .entry = &notice_kept_entry},
    {.kind = KEEP_SLOT_CLOSED, .most = 3, .entry = &notice_closed_entry},
    {.kind = KEEP_SLOT_REFUSED, .most = 1, .entry = &notice_refused_entry},
};

static const ev_emit keep_over_emits[] = {
    {.kind = KEEP_SLOT_CLOSED, .most = 2, .entry = &notice_closed_entry},
};

static const ev_handler keep_handlers[] = {
    {.kind = KEEP_SLOT_RAISE, .least = sizeof(notice_raise), .entry = &notice_raise_entry, .handle = keep_thunk_raise,
     .emits = keep_raise_emits, .emit_count = sizeof keep_raise_emits / sizeof keep_raise_emits[0]},
    {.kind = KEEP_SLOT_OVER, .least = sizeof(notice_over), .entry = &notice_over_entry, .handle = keep_thunk_over,
     .emits = keep_over_emits, .emit_count = sizeof keep_over_emits / sizeof keep_over_emits[0]},
};

static const ev_fold keep_book_folds[] = {
    {.kind = KEEP_SLOT_KEPT, .least = sizeof(notice_kept), .entry = &notice_kept_entry, .fold = keep_book_thunk_kept},
    {.kind = KEEP_SLOT_CLOSED, .least = sizeof(notice_closed), .entry = &notice_closed_entry, .fold = keep_book_thunk_closed},
    {.kind = KEEP_SLOT_ANSWERED, .least = sizeof(notice_answered), .entry = &notice_answered_entry, .fold = keep_book_thunk_answered},
    {.kind = KEEP_SLOT_HANDED, .least = sizeof(notice_handed), .entry = &notice_handed_entry, .fold = keep_book_thunk_handed},
    {.kind = KEEP_SLOT_LATER, .least = sizeof(notice_later), .entry = &notice_later_entry, .fold = keep_book_thunk_later},
};

static const ev_fold keep_heard_folds[] = {
    {.kind = KEEP_SLOT_RAISE, .least = sizeof(notice_raise), .entry = &notice_raise_entry, .fold = keep_heard_thunk_raise},
    {.kind = KEEP_SLOT_OVER, .least = sizeof(notice_over), .entry = &notice_over_entry, .fold = keep_heard_thunk_over},
    {.kind = KEEP_SLOT_KEPT, .least = sizeof(notice_kept), .entry = &notice_kept_entry, .fold = keep_heard_thunk_kept},
    {.kind = KEEP_SLOT_CLOSED, .least = sizeof(notice_closed), .entry = &notice_closed_entry, .fold = keep_heard_thunk_closed},
    {.kind = KEEP_SLOT_REFUSED, .least = sizeof(notice_refused), .entry = &notice_refused_entry, .fold = keep_heard_thunk_refused},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = keep_heard_thunk_step_refused},
};

static const ev_selector keep_selectors[] = {
    {.name = "notice.book", .offset = offsetof(keep_state, book), .bytes = sizeof(notice_book),
     .folds = keep_book_folds, .fold_count = sizeof keep_book_folds / sizeof keep_book_folds[0]},
    {.name = "notice.kinds", .offset = offsetof(keep_state, table), .bytes = sizeof(notice_keep_table)},
    {.name = "notice.heard", .offset = offsetof(keep_state, heard), .bytes = sizeof(notice_keep_heard),
     .folds = keep_heard_folds, .fold_count = sizeof keep_heard_folds / sizeof keep_heard_folds[0]},
};

static const ev_read keep_reads[] = {
    {.selector = "notice.book", .bytes = sizeof(notice_book)},
    {.selector = "notice.kinds", .bytes = sizeof(notice_keep_table)},
    {.selector = "notice.heard", .bytes = sizeof(notice_keep_heard)},
};

const ev_module keep_module = {
    .name = "notice.keep",
    .handlers = keep_handlers,
    .handler_count = sizeof keep_handlers / sizeof keep_handlers[0],
    .reads = keep_reads,
    .read_count = sizeof keep_reads / sizeof keep_reads[0],
    .selectors = keep_selectors,
    .selector_count = sizeof keep_selectors / sizeof keep_selectors[0],
    .slots = keep_slots,
    .slot_count = sizeof keep_slots / sizeof keep_slots[0],
    .state_bytes = sizeof(keep_state),
    .scratch_bytes = sizeof(notice_book),
};

const notice_book *keep_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(notice_book));
}

const notice_keep_table *keep_read_table(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(notice_keep_table));
}

const notice_keep_heard *keep_read_heard(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(notice_keep_heard));
}

unsigned char *keep_emit_kept(ev_out *out, const notice_kept *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, KEEP_SLOT_KEPT, NOTICE_KEEP_KEPT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool keep_emit_closed(ev_out *out, const notice_closed *event) {
    unsigned char *payload = ev_reserve(out, KEEP_SLOT_CLOSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool keep_emit_refused(ev_out *out, const notice_refused *event) {
    unsigned char *payload = ev_reserve(out, KEEP_SLOT_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
