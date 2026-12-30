#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static void posting_setup_owners_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_setup_owners_on_added(state, head, &event, tail);
}

static void posting_setup_owners_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_setup_owners_on_email_set(state, head, &event, tail);
}

static void posting_setup_owners_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    posting_setup_owners_on_removed(state, head, &event);
}

static void posting_setup_owners_thunk_owners_seeded(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posting_setup_owners_on_owners_seeded(state, head, &event, tail);
}

static void posting_setup_owners_thunk_audited(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_setup_audited event;
    memcpy(&event, payload, sizeof event);
    posting_setup_owners_on_audited(state, head, &event);
}

static void posting_setup_owners_thunk_notices_set(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_notices_set event;
    memcpy(&event, payload, sizeof event);
    posting_setup_owners_on_notices_set(state, head, &event);
}

static void posting_setup_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    posting_setup_on_call_asked(view, head, &event, out);
}

static void posting_setup_thunk_setup_show_wanted(const ev_view *view, const ev_head *head,
                                                  const unsigned char *payload, ev_out *out) {
    editorial_setup_show_wanted event;
    memcpy(&event, payload, sizeof event);
    posting_setup_on_setup_show_wanted(view, head, &event, out);
}

static const ev_emit posting_setup_call_asked_emits[] = {
    {.kind = EDITORIAL_CHANNEL_SET, .most = 1, .entry = &editorial_channel_set_entry},
    {.kind = EDITORIAL_CHANNEL_DESC, .most = 1, .entry = &editorial_channel_desc_entry},
    {.kind = EDITORIAL_ROUTE_SET, .most = 1, .entry = &editorial_route_set_entry},
    {.kind = EDITORIAL_ROUTE_IDS_SET, .most = 1, .entry = &editorial_route_ids_set_entry},
    {.kind = EDITORIAL_IMAGE_BASE_SET, .most = 1, .entry = &editorial_image_base_set_entry},
    {.kind = EDITORIAL_MISSED_LIMIT_SET, .most = 1, .entry = &editorial_missed_limit_set_entry},
    {.kind = EDITORIAL_PLANNING_WINDOW_SET, .most = 1, .entry = &editorial_planning_window_set_entry},
    {.kind = EDITORIAL_POSTING_EDITOR_SET, .most = 1, .entry = &editorial_posting_editor_set_entry},
    {.kind = EDITORIAL_POSTING_APPROVER_SET, .most = 1, .entry = &editorial_posting_approver_set_entry},
    {.kind = EDITORIAL_RULE_ZONE_SET, .most = 1, .entry = &editorial_rule_zone_set_entry},
    {.kind = EDITORIAL_RULE_CADENCE_SET, .most = 1, .entry = &editorial_rule_cadence_set_entry},
    {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .most = 1, .entry = &editorial_rule_quiet_date_set_entry},
    {.kind = EDITORIAL_RULE_QUIET_DATE_REMOVED, .most = 1, .entry = &editorial_rule_quiet_date_removed_entry},
    {.kind = EDITORIAL_RULE_TERM_ADDED, .most = 1, .entry = &editorial_rule_term_added_entry},
    {.kind = EDITORIAL_RULE_TERM_REMOVED, .most = 1, .entry = &editorial_rule_term_removed_entry},
    {.kind = EDITORIAL_RULE_SLOT_SET, .most = 1, .entry = &editorial_rule_slot_set_entry},
    {.kind = EDITORIAL_RULE_SLOT_REMOVED, .most = 1, .entry = &editorial_rule_slot_removed_entry},
    {.kind = EDITORIAL_SETUP_AUDITED, .most = 1, .entry = &editorial_setup_audited_entry},
    {.kind = EDITORIAL_SETUP_SHOW_WANTED, .most = 1, .entry = &editorial_setup_show_wanted_entry},
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_emit posting_setup_setup_show_wanted_emits[] = {
    {.kind = EDITORIAL_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = EDITORIAL_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
    {.kind = EDITORIAL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler posting_setup_handlers[] = {
    {.kind = EDITORIAL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = posting_setup_thunk_call_asked, .emits = posting_setup_call_asked_emits,
     .emit_count = sizeof posting_setup_call_asked_emits / sizeof posting_setup_call_asked_emits[0]},
    {.kind = EDITORIAL_SETUP_SHOW_WANTED, .least = sizeof(editorial_setup_show_wanted),
     .entry = &editorial_setup_show_wanted_entry, .handle = posting_setup_thunk_setup_show_wanted,
     .emits = posting_setup_setup_show_wanted_emits,
     .emit_count = sizeof posting_setup_setup_show_wanted_emits / sizeof posting_setup_setup_show_wanted_emits[0]},
};

static const ev_fold posting_setup_owners_folds[] = {
    {.kind = POSTING_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = posting_setup_owners_thunk_added},
    {.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = posting_setup_owners_thunk_email_set},
    {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = posting_setup_owners_thunk_removed},
    {.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded),
     .entry = &people_owners_seeded_entry, .fold = posting_setup_owners_thunk_owners_seeded},
    {.kind = EDITORIAL_SETUP_AUDITED, .least = sizeof(editorial_setup_audited),
     .entry = &editorial_setup_audited_entry, .fold = posting_setup_owners_thunk_audited},
    {.kind = EDITORIAL_NOTICES_SET, .least = sizeof(editorial_notices_set), .entry = &editorial_notices_set_entry,
     .fold = posting_setup_owners_thunk_notices_set},
};

static const ev_selector posting_setup_selectors[] = {
    {.name = "editorial.setup_owners", .offset = 0, .bytes = sizeof(posting_setup_state),
     .folds = posting_setup_owners_folds,
     .fold_count = sizeof posting_setup_owners_folds / sizeof posting_setup_owners_folds[0]},
};

static const ev_read posting_setup_reads[] = {
    {.selector = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)},
    {.selector = "editorial.posting_access", .bytes = sizeof(posting_ask_access)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "editorial.drafting", .bytes = sizeof(drafting_state)},
    {.selector = "editorial.schedule", .bytes = sizeof(schedule_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.week_batch", .bytes = sizeof(week_batch_state)},
};

const ev_module posting_setup_module = {
    .name = "editorial.posting_setup",
    .handlers = posting_setup_handlers,
    .handler_count = sizeof posting_setup_handlers / sizeof posting_setup_handlers[0],
    .reads = posting_setup_reads,
    .read_count = sizeof posting_setup_reads / sizeof posting_setup_reads[0],
    .selectors = posting_setup_selectors,
    .selector_count = sizeof posting_setup_selectors / sizeof posting_setup_selectors[0],
    .state_bytes = sizeof(posting_setup_state),
    .scratch_bytes = sizeof(posting_setup_scratch),
};

const posting_setup_state *posting_setup_read_owners(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posting_setup_state));
}

const posting_ask_access *posting_setup_read_access(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(posting_ask_access));
}

const rules_state *posting_setup_read_rules(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(rules_state));
}

const drafting_state *posting_setup_read_drafting(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(drafting_state));
}

const schedule_state *posting_setup_read_schedule(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(schedule_state));
}

const posting_content_state *posting_setup_read_content(const ev_view *view) {
    enum { row = 5 }; return ev_view_state(view, row, sizeof(posting_content_state));
}

const posts_state *posting_setup_read_posts(const ev_view *view) {
    enum { row = 6 }; return ev_view_state(view, row, sizeof(posts_state));
}

const week_batch_state *posting_setup_read_week_batch(const ev_view *view) {
    enum { row = 7 }; return ev_view_state(view, row, sizeof(week_batch_state));
}

unsigned char *posting_setup_emit_channel_set(ev_out *out, const editorial_channel_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CHANNEL_SET, EDITORIAL_CHANNEL_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *posting_setup_emit_channel_desc(ev_out *out, const editorial_channel_desc *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CHANNEL_DESC, EDITORIAL_CHANNEL_DESC_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool posting_setup_emit_route_set(ev_out *out, const editorial_route_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_ROUTE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *posting_setup_emit_route_ids_set(ev_out *out, const editorial_route_ids_set *event,
                                                uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_ROUTE_IDS_SET, EDITORIAL_ROUTE_IDS_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *posting_setup_emit_image_base_set(ev_out *out, const editorial_image_base_set *event,
                                                 uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_IMAGE_BASE_SET, EDITORIAL_IMAGE_BASE_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

void posting_setup_emit_missed_limit_set(ev_out *out, const editorial_missed_limit_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_MISSED_LIMIT_SET, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool posting_setup_emit_planning_window_set(ev_out *out, const editorial_planning_window_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PLANNING_WINDOW_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posting_setup_emit_editor_set(ev_out *out, const editorial_posting_editor_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POSTING_EDITOR_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posting_setup_emit_approver_set(ev_out *out, const editorial_posting_approver_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POSTING_APPROVER_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posting_setup_emit_rule_zone_set(ev_out *out, const editorial_rule_zone_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_ZONE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posting_setup_emit_rule_cadence_set(ev_out *out, const editorial_rule_cadence_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_CADENCE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posting_setup_emit_rule_quiet_set(ev_out *out, const editorial_rule_quiet_date *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_QUIET_DATE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posting_setup_emit_rule_quiet_rem(ev_out *out, const editorial_rule_quiet_date *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_QUIET_DATE_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *posting_setup_emit_rule_term_add(ev_out *out, const editorial_rule_term *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_TERM_ADDED, EDITORIAL_RULE_TERM_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *posting_setup_emit_rule_term_rem(ev_out *out, const editorial_rule_term *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_TERM_REMOVED, EDITORIAL_RULE_TERM_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool posting_setup_emit_rule_slot_set(ev_out *out, const editorial_rule_slot_set *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_SLOT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posting_setup_emit_rule_slot_rem(ev_out *out, const editorial_rule_slot_removed *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_RULE_SLOT_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void posting_setup_emit_setup_audited(ev_out *out, const editorial_setup_audited *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SETUP_AUDITED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

void posting_setup_emit_setup_show_wanted(ev_out *out, const editorial_setup_show_wanted *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SETUP_SHOW_WANTED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *posting_setup_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

void posting_setup_emit_io_blob_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *posting_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
