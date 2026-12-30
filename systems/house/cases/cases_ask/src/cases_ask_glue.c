#include <stddef.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

static void cases_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    cases_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit cases_ask_call_asked_emits[] = {
    {.kind = CASES_CASE_SET, .most = 1, .entry = &cases_case_set_entry},
    {.kind = CASES_ACCESS_SET, .most = 1, .entry = &cases_access_set_entry},
    {.kind = CASES_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
    {.kind = CASES_VIEWED, .most = 1, .entry = &cases_viewed_entry},
    {.kind = CASES_PERSON_SET, .most = 1, .entry = &cases_person_set_entry},
    {.kind = CASES_PERSON_ROLE, .most = 1, .entry = &cases_person_role_entry},
    {.kind = CASES_RELATED, .most = 1, .entry = &cases_related_entry},
    {.kind = CASES_ENTRY_ADDED, .most = 1, .entry = &cases_entry_added_entry},
    {.kind = CASES_ACTION_SET, .most = 1, .entry = &cases_action_set_entry},
    {.kind = CASES_ACTION_DONE, .most = 1, .entry = &cases_action_done_entry},
    {.kind = CASES_OUTCOME_SET, .most = 1, .entry = &cases_outcome_set_entry},
    {.kind = CASES_ERASED, .most = 1, .entry = &cases_erased_entry},
};

static const ev_handler cases_ask_handlers[] = {
    {.kind = CASES_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = cases_ask_thunk_call_asked,
     .emits = cases_ask_call_asked_emits,
     .emit_count = sizeof cases_ask_call_asked_emits / sizeof cases_ask_call_asked_emits[0]},
};

static const ev_read cases_ask_reads[] = {
    {.selector = "house.roles", .bytes = sizeof(house_roles_book)},
    {.selector = "cases.book", .bytes = sizeof(cases_book)},
    {.selector = "cases.text", .bytes = sizeof(cases_text)},
    {.selector = "cases.people", .bytes = sizeof(cases_people)},
    {.selector = "cases.entries", .bytes = sizeof(cases_entries)},
    {.selector = "cases.actions", .bytes = sizeof(cases_actions)},
    {.selector = "cases.audit", .bytes = sizeof(cases_audit_book)},
    {.selector = "cases.media", .bytes = sizeof(cases_media_book)},
};

const ev_module cases_ask_module = {
    .name = "cases.ask",
    .handlers = cases_ask_handlers,
    .handler_count = sizeof cases_ask_handlers / sizeof cases_ask_handlers[0],
    .reads = cases_ask_reads,
    .read_count = sizeof cases_ask_reads / sizeof cases_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(cases_ask_scratch),
};

unsigned char *cases_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_case_set(ev_out *out, const cases_case_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_CASE_SET, CASES_ASK_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool cases_ask_emit_access_set(ev_out *out, const cases_access_set *event) {
    unsigned char *payload = ev_reserve(out, CASES_ACCESS_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void cases_ask_emit_viewed(ev_out *out, const cases_viewed *event) {
    unsigned char *payload = ev_reserve(out, CASES_VIEWED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *cases_ask_emit_person_set(ev_out *out, const cases_person_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_PERSON_SET, CASES_ASK_PERSON_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_person_role(ev_out *out, const cases_person_role *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_PERSON_ROLE, CASES_ASK_ROLE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_related(ev_out *out, const cases_related *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_RELATED, CASES_ASK_RELATED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_entry_added(ev_out *out, const cases_entry_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_ENTRY_ADDED, CASES_ASK_ENTRY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_action_set(ev_out *out, const cases_action_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_ACTION_SET, CASES_ASK_ACTION_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_action_done(ev_out *out, const cases_action_done *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_ACTION_DONE, CASES_ASK_DONE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_outcome_set(ev_out *out, const cases_outcome_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_OUTCOME_SET, CASES_ASK_OUTCOME_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *cases_ask_emit_erased(ev_out *out, const cases_erased *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CASES_ERASED, CASES_ASK_ERASED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const house_roles_book *cases_ask_read_roles(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(house_roles_book));
}

const cases_book *cases_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(cases_book));
}

const cases_text *cases_ask_read_text(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(cases_text));
}

const cases_people *cases_ask_read_people(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(cases_people));
}

const cases_entries *cases_ask_read_entries(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(cases_entries));
}

const cases_actions *cases_ask_read_actions(const ev_view *view) {
    enum { row = 5 }; return ev_view_state(view, row, sizeof(cases_actions));
}

const cases_audit_book *cases_ask_read_audit(const ev_view *view) {
    enum { row = 6 }; return ev_view_state(view, row, sizeof(cases_audit_book));
}

const cases_media_book *cases_ask_read_media(const ev_view *view) {
    enum { row = 7 }; return ev_view_state(view, row, sizeof(cases_media_book));
}
