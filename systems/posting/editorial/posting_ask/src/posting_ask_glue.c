#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static void posting_ask_access_thunk_approver_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_approver_set event;
    memcpy(&event, payload, sizeof event);
    posting_ask_access_on_approver_set(state, head, &event);
}

static void posting_ask_access_thunk_editor_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_editor_set event;
    memcpy(&event, payload, sizeof event);
    posting_ask_access_on_editor_set(state, head, &event);
}

static void posting_ask_access_thunk_audited(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_posting_audited event;
    memcpy(&event, payload, sizeof event);
    posting_ask_access_on_audited(state, head, &event);
}

static void posting_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    posting_ask_on_call_asked(view, head, &event, out);
}

static void posting_ask_thunk_posting_edit_blob(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                                ev_out *out) {
    editorial_posting_edit_blob event;
    memcpy(&event, payload, sizeof event);
    posting_ask_on_posting_edit_blob(view, head, &event, out);
}

static const ev_emit posting_ask_call_asked_emits[] = {
    {.kind = EDITORIAL_POSTING_EDIT_BLOB, .most = 1, .entry = &editorial_posting_edit_blob_entry},
    {.kind = EDITORIAL_POST_STALE, .most = 1, .entry = &editorial_post_stale_entry},
    {.kind = EDITORIAL_POST_NAMES_SET, .most = 1, .entry = &editorial_post_names_set_entry},
    {.kind = EDITORIAL_EDIT_WANTED, .most = 1, .entry = &editorial_edit_wanted_entry},
    {.kind = EDITORIAL_APPROVE_WANTED, .most = POSTING_APPROVE_PERIOD_MAX, .entry = &editorial_approve_wanted_entry},
    {.kind = EDITORIAL_REJECT_WANTED, .most = 1, .entry = &editorial_reject_wanted_entry},
    {.kind = EDITORIAL_WITHDRAW_WANTED, .most = 1, .entry = &editorial_withdraw_wanted_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .most = POSTING_ASK_SETTLED_MAX, .entry = &editorial_pub_follow_closed_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_OP, .most = POSTING_ASK_SETTLED_MAX, .entry = &editorial_pub_follow_op_entry},
    {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .most = POSTING_ASK_SETTLED_MAX, .entry = &editorial_pub_follow_alert_entry},
    {.kind = EDITORIAL_PUB_DUE_WANTED, .most = 1, .entry = &editorial_pub_due_wanted_entry},
    {.kind = EDITORIAL_PUB_LIVE_REPORT, .most = 1, .entry = &editorial_pub_live_report_entry},
    {.kind = EDITORIAL_PUB_FAILED_REPORT, .most = 1, .entry = &editorial_pub_failed_report_entry},
    {.kind = EDITORIAL_SCHEDULE_WANTED, .most = 1, .entry = &editorial_schedule_wanted_entry},
    {.kind = EDITORIAL_DESK_CLEARED, .most = 1, .entry = &editorial_desk_cleared_entry},
    {.kind = EDITORIAL_POSTING_ANSWERED, .most = 1, .entry = &editorial_posting_answered_entry},
    {.kind = EDITORIAL_POSTING_AUDITED, .most = 1, .entry = &editorial_posting_audited_entry},
};

static const ev_emit posting_ask_posting_edit_blob_emits[] = {
    {.kind = EDITORIAL_POST_STALE, .most = 1, .entry = &editorial_post_stale_entry},
    {.kind = EDITORIAL_POST_NAMES_SET, .most = 1, .entry = &editorial_post_names_set_entry},
    {.kind = EDITORIAL_EDIT_WANTED, .most = 1, .entry = &editorial_edit_wanted_entry},
    {.kind = EDITORIAL_POSTING_ANSWERED, .most = 1, .entry = &editorial_posting_answered_entry},
    {.kind = EDITORIAL_POSTING_AUDITED, .most = 1, .entry = &editorial_posting_audited_entry},
};

static const ev_handler posting_ask_handlers[] = {
    {.kind = EDITORIAL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = posting_ask_thunk_call_asked, .emits = posting_ask_call_asked_emits,
     .emit_count = sizeof posting_ask_call_asked_emits / sizeof posting_ask_call_asked_emits[0]},
    {.kind = EDITORIAL_POSTING_EDIT_BLOB, .least = sizeof(editorial_posting_edit_blob),
     .entry = &editorial_posting_edit_blob_entry, .handle = posting_ask_thunk_posting_edit_blob,
     .emits = posting_ask_posting_edit_blob_emits,
     .emit_count = sizeof posting_ask_posting_edit_blob_emits / sizeof posting_ask_posting_edit_blob_emits[0]},
};

static const ev_fold posting_ask_access_folds[] = {
    {.kind = EDITORIAL_POSTING_APPROVER_SET, .least = sizeof(editorial_posting_approver_set),
     .entry = &editorial_posting_approver_set_entry, .fold = posting_ask_access_thunk_approver_set},
    {.kind = EDITORIAL_POSTING_EDITOR_SET, .least = sizeof(editorial_posting_editor_set),
     .entry = &editorial_posting_editor_set_entry, .fold = posting_ask_access_thunk_editor_set},
    {.kind = EDITORIAL_POSTING_AUDITED, .least = sizeof(editorial_posting_audited),
     .entry = &editorial_posting_audited_entry, .fold = posting_ask_access_thunk_audited},
};

static const ev_selector posting_ask_selectors[] = {
    {.name = "editorial.posting_access", .offset = offsetof(posting_ask_state, access),
     .bytes = sizeof(posting_ask_access), .folds = posting_ask_access_folds,
     .fold_count = sizeof posting_ask_access_folds / sizeof posting_ask_access_folds[0]},
};

static const ev_read posting_ask_reads[] = {
    {.selector = "editorial.posting_access", .bytes = sizeof(posting_ask_access)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.publications", .bytes = sizeof(publications_book)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.schedule", .bytes = sizeof(schedule_state)},
    {.selector = "editorial.week_batch", .bytes = sizeof(week_batch_state)},
    {.selector = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)},
    {.selector = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)},
    {.selector = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)},
};

const ev_module posting_ask_module = {
    .name = "editorial.posting_ask",
    .handlers = posting_ask_handlers,
    .handler_count = sizeof posting_ask_handlers / sizeof posting_ask_handlers[0],
    .reads = posting_ask_reads,
    .read_count = sizeof posting_ask_reads / sizeof posting_ask_reads[0],
    .selectors = posting_ask_selectors,
    .selector_count = sizeof posting_ask_selectors / sizeof posting_ask_selectors[0],
    .state_bytes = sizeof(posting_ask_state),
    .scratch_bytes = sizeof(posting_ask_scratch),
};

const posting_ask_access *posting_ask_read_access(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_ask_access));
}

const posts_state *posting_ask_read_posts(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posts_state));
}

const publications_book *posting_ask_read_pubs(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(publications_book));
}

const drafting_state *posting_ask_read_drafting(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(drafting_state));
}

const rules_state *posting_ask_read_rules(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(rules_state));
}

const posting_content_state *posting_ask_read_content(const ev_view *view) {
    enum { row = 5 }; return ev_view_state(view, row, sizeof(posting_content_state));
}

const schedule_state *posting_ask_read_schedule(const ev_view *view) {
    enum { row = 6 }; return ev_view_state(view, row, sizeof(schedule_state));
}

const week_batch_state *posting_ask_read_week_batch(const ev_view *view) {
    enum { row = 7 }; return ev_view_state(view, row, sizeof(week_batch_state));
}

const pub_follow_state *posting_ask_read_follow(const ev_view *view) {
    enum { row = 8 }; return ev_view_state(view, row, sizeof(pub_follow_state));
}

const posting_alerts_state *posting_ask_read_alerts(const ev_view *view) {
    enum { row = 10 }; return ev_view_state(view, row, sizeof(posting_alerts_state));
}

const pub_marks_state *posting_ask_read_marks(const ev_view *view) {
    enum { row = 9 }; return ev_view_state(view, row, sizeof(pub_marks_state));
}

bool posting_ask_emit_post_stale(ev_out *out, const editorial_post_stale *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_STALE, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

void posting_ask_emit_edit_blob(ev_out *out, const editorial_posting_edit_blob *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POSTING_EDIT_BLOB, sizeof *event);
    if (payload == NULL) return; memcpy(payload, event, sizeof *event); ev_commit(out);
}

bool posting_ask_emit_approve_wanted(ev_out *out, const editorial_approve_wanted *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_APPROVE_WANTED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

bool posting_ask_emit_follow_alert(ev_out *out, const editorial_pub_follow_alert *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FOLLOW_ALERT, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

bool posting_ask_emit_follow_closed(ev_out *out, const editorial_pub_follow_closed *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FOLLOW_CLOSED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

bool posting_ask_emit_pub_due_wanted(ev_out *out, const editorial_pub_due_wanted *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_DUE_WANTED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

bool posting_ask_emit_pub_failed(ev_out *out, const editorial_pub_failed_report *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FAILED_REPORT, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

bool posting_ask_emit_schedule_wanted(ev_out *out, const editorial_schedule_wanted *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SCHEDULE_WANTED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

void posting_ask_emit_posting_audited(ev_out *out, const editorial_posting_audited *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POSTING_AUDITED, sizeof *event);
    if (payload == NULL) return; memcpy(payload, event, sizeof *event); ev_commit(out);
}

bool posting_ask_emit_desk_cleared(ev_out *out, const editorial_desk_cleared *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_DESK_CLEARED, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

bool posting_ask_emit_names(ev_out *out, const editorial_post_names_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_NAMES_SET, sizeof *event);
    if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}

unsigned char *posting_ask_emit_edit_wanted(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_EDIT_WANTED, EDITORIAL_DRAFT_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL; memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}

unsigned char *posting_ask_emit_reject_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_REJECT_WANTED, EDITORIAL_NOTE_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL; memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}

unsigned char *posting_ask_emit_withdraw_wanted(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_WITHDRAW_WANTED, EDITORIAL_NOTE_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL; memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}

unsigned char *posting_ask_emit_follow_op(ev_out *out, const editorial_pub_follow_op *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_FOLLOW_OP, EDITORIAL_PUB_FOLLOW_OP_BYTES + tail_bytes);
    if (payload == NULL) return NULL; memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}

unsigned char *posting_ask_emit_pub_live(ev_out *out, const editorial_pub_live_report *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_LIVE_REPORT, EDITORIAL_PUB_LIVE_REPORT_BYTES + tail_bytes);
    if (payload == NULL) return NULL; memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}

unsigned char *posting_ask_emit_posting_answered(ev_out *out, const editorial_posting_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POSTING_ANSWERED, EDITORIAL_POSTING_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL; memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
