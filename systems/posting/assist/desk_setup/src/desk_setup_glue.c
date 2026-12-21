#include <stddef.h>
#include <string.h>

#include "systems/posting/assist/desk_setup/src/desk_setup_internal.h"

static void desk_setup_owners_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_setup_owners_on_added(state, head, &event, tail);
}

static void desk_setup_owners_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_setup_owners_on_email_set(state, head, &event, tail);
}

static void desk_setup_owners_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    desk_setup_owners_on_removed(state, head, &event);
}

static void desk_setup_owners_thunk_owners_seeded(void *state, const ev_head *head, const unsigned char *payload) {
    people_owners_seeded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_setup_owners_on_owners_seeded(state, head, &event, tail);
}

static void desk_setup_owners_thunk_audited(void *state, const ev_head *head, const unsigned char *payload) {
    assist_setup_audited event;
    memcpy(&event, payload, sizeof event);
    desk_setup_owners_on_audited(state, head, &event);
}

static void desk_setup_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    desk_setup_on_call_asked(view, head, &event, out);
}

static const ev_emit desk_setup_call_asked_emits[] = {
    {.kind = ASSIST_DESK_CALLER_SET, .most = 1, .entry = &assist_desk_caller_set_entry},
    {.kind = ASSIST_DESK_SITE_SET, .most = 1, .entry = &assist_desk_site_set_entry},
    {.kind = ASSIST_DESK_LEASE_MINUTES_SET, .most = 1, .entry = &assist_desk_lease_minutes_set_entry},
    {.kind = ASSIST_PLAYBOOK_SET, .most = 1, .entry = &assist_playbook_set_entry},
    {.kind = ASSIST_SETUP_AUDITED, .most = 1, .entry = &assist_setup_audited_entry},
    {.kind = ASSIST_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler desk_setup_handlers[] = {
    {.kind = ASSIST_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = desk_setup_thunk_call_asked, .emits = desk_setup_call_asked_emits,
     .emit_count = sizeof desk_setup_call_asked_emits / sizeof desk_setup_call_asked_emits[0]},
};

static const ev_fold desk_setup_owners_folds[] = {
    {.kind = POSTING_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = desk_setup_owners_thunk_added},
    {.kind = POSTING_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = desk_setup_owners_thunk_email_set},
    {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = desk_setup_owners_thunk_removed},
    {.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .least = sizeof(people_owners_seeded),
     .entry = &people_owners_seeded_entry, .fold = desk_setup_owners_thunk_owners_seeded},
    {.kind = ASSIST_SETUP_AUDITED, .least = sizeof(assist_setup_audited),
     .entry = &assist_setup_audited_entry, .fold = desk_setup_owners_thunk_audited},
};

static const ev_selector desk_setup_selectors[] = {
    {.name = "assist.setup_owners", .offset = 0, .bytes = sizeof(desk_setup_state),
     .folds = desk_setup_owners_folds,
     .fold_count = sizeof desk_setup_owners_folds / sizeof desk_setup_owners_folds[0]},
};

static const ev_read desk_setup_reads[] = {
    {.selector = "assist.setup_owners", .bytes = sizeof(desk_setup_state)},
    {.selector = "assist.desk_ask", .bytes = sizeof(desk_ask_state)},
    {.selector = "assist.desk_jobs", .bytes = sizeof(desk_jobs_state)},
};

const ev_module desk_setup_module = {
    .name = "assist.desk_setup",
    .handlers = desk_setup_handlers,
    .handler_count = sizeof desk_setup_handlers / sizeof desk_setup_handlers[0],
    .reads = desk_setup_reads,
    .read_count = sizeof desk_setup_reads / sizeof desk_setup_reads[0],
    .selectors = desk_setup_selectors,
    .selector_count = sizeof desk_setup_selectors / sizeof desk_setup_selectors[0],
    .state_bytes = sizeof(desk_setup_state),
    .scratch_bytes = sizeof(desk_setup_scratch),
};

const desk_setup_state *desk_setup_read_owners(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(desk_setup_state));
}

const desk_ask_state *desk_setup_read_ask(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(desk_ask_state));
}

const desk_jobs_state *desk_setup_read_jobs(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(desk_jobs_state));
}

bool desk_setup_emit_caller_set(ev_out *out, const assist_desk_caller_set *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_DESK_CALLER_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool desk_setup_emit_site_set(ev_out *out, const assist_desk_site_set *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_DESK_SITE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool desk_setup_emit_lease_set(ev_out *out, const assist_desk_lease_minutes_set *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_DESK_LEASE_MINUTES_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *desk_setup_emit_playbook_set(ev_out *out, const assist_playbook_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ASSIST_PLAYBOOK_SET, ASSIST_PLAYBOOK_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool desk_setup_emit_setup_audited(ev_out *out, const assist_setup_audited *event) {
    unsigned char *payload = ev_reserve(out, ASSIST_SETUP_AUDITED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *desk_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ASSIST_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
