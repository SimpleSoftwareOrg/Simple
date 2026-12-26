#include <stdbool.h>
#include <stdint.h>

#include "systems/access/work/access_view/src/access_view_glue.h"

typedef struct access_view_list_spec {
    rows_fill_fn fill;
    rows_fill_fn fill_data;
    const rows_table *table;
} access_view_list_spec;

static access_view_world access_view_read_world(const ev_view *view) {
    access_view_world world = {
        .members = access_view_read_members(view),
        .teams = access_view_read_teams(view),
        .invites = access_view_read_invites(view),
        .keys = access_view_read_keys(view),
        .sessions = access_view_read_sessions(view),
        .waiting = access_view_read_waiting(view),
        .book = access_view_read_book(view),
        .openers = access_view_read_openers(view),
        .pending = access_view_read_pending(view),
        .taken = access_view_read_taken(view),
    };
    return world;
}

static bool access_view_world_complete(const access_view_world *world) {
    if (world->members == NULL || world->teams == NULL || world->invites == NULL) return false;
    if (world->keys == NULL || world->sessions == NULL || world->waiting == NULL) return false;
    if (world->book == NULL || world->openers == NULL) return false;
    return world->pending != NULL && world->taken != NULL;
}

static void access_view_send(ev_out *out, uint64_t conn, const rows_reply *reply) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, conn, &fixed);
    unsigned char *tail = access_view_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill_asked(reply, &fixed, tail);
    ev_commit(out);
}

static access_view_list_spec access_view_list_for(uint16_t tool) {
    switch (tool) {
    case ACCESS_TOOL_PEOPLE_LIST: return (access_view_list_spec){access_view_fill_people, access_view_data_people, &access_view_people_table};
    case ACCESS_TOOL_TEAMS_LIST: return (access_view_list_spec){access_view_fill_teams, access_view_data_teams, &access_view_teams_table};
    case ACCESS_TOOL_INVITATIONS_LIST:
        return (access_view_list_spec){access_view_fill_invitations, access_view_data_invitations, &access_view_invitations_table};
    case ACCESS_TOOL_PASSKEYS_LIST:
        return (access_view_list_spec){access_view_fill_passkeys, access_view_data_passkeys, &access_view_passkeys_table};
    case ACCESS_TOOL_SESSIONS_LIST:
        return (access_view_list_spec){access_view_fill_sessions, access_view_data_sessions, &access_view_sessions_table};
    case ACCESS_TOOL_ACTS_LIST: return (access_view_list_spec){access_view_fill_acts, access_view_data_acts, &access_view_acts_table};
    case ACCESS_TOOL_KEYS_LIST: return (access_view_list_spec){access_view_fill_keys, access_view_data_keys, &access_view_keys_table};
    case ACCESS_TOOL_OPENERS_LIST:
        return (access_view_list_spec){access_view_fill_openers, access_view_data_openers, &access_view_openers_table};
    default: return (access_view_list_spec){NULL, NULL, NULL};
    }
}

static bool access_view_done_tool_known(uint16_t tool) {
    return tool == ACCESS_TOOL_INVITATION_WITHDRAW || tool == ACCESS_TOOL_PERSON_REMOVE || tool == ACCESS_TOOL_TEAM_TAKE_OUT ||
           tool == ACCESS_TOOL_PASSKEY_REMOVE || tool == ACCESS_TOOL_SESSION_END || tool == ACCESS_TOOL_ACT_REFUSE;
}

static rows_reply access_view_nonlist_reply(const access_answered *event, const access_view_subject *subject) {
    switch (event->outcome) {
    case ACCESS_DONE:
        return (rows_reply){.fill = access_view_fill_done, .subject = subject, .is_error = access_view_done_tool_known(event->call.ticket.tool) ? 0 : 1};
    case ACCESS_OPEN_ALREADY: return (rows_reply){.fill = access_view_fill_open_already, .subject = subject};
    case ACCESS_PAGE: return (rows_reply){.fill = access_view_fill_page, .subject = subject};
    case ACCESS_BAD_ARGUMENTS: return (rows_reply){.fill = access_view_fill_bad_arguments, .subject = subject, .is_error = 1};
    case ACCESS_REFUSED: return (rows_reply){.fill = access_view_fill_refused, .subject = subject, .is_error = 1};
    default: return (rows_reply){.fill = access_view_fill_broken, .subject = subject, .is_error = 1};
    }
}

static rows_reply access_view_reply_for(const access_answered *event, const access_view_subject *subject, uint32_t tail_bytes) {
    if (event->text_bytes != tail_bytes || event->outcome == 0u || event->outcome > ACCESS_BROKEN || event->call.ticket.tool >= ACCESS_TOOL_COUNT) {
        return (rows_reply){.fill = access_view_fill_broken, .subject = subject, .is_error = 1};
    }
    if (event->outcome == ACCESS_LIST) {
        access_view_list_spec spec = access_view_list_for(event->call.ticket.tool);
        if (spec.fill == NULL) return (rows_reply){.fill = access_view_fill_broken, .subject = subject, .is_error = 1};
        return (rows_reply){.fill = spec.fill, .subject = subject, .fill_data = spec.fill_data, .table = spec.table};
    }
    return access_view_nonlist_reply(event, subject);
}

void access_view_on_access_answered(const ev_view *view, const ev_head *head, const access_answered *event, ev_out *out) {
    access_view_world world = access_view_read_world(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    access_view_subject subject = {.world = world, .answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                   .number = event->number, .now_us = head->time_us};
    if (!access_view_world_complete(&world)) {
        rows_reply broken = {.fill = access_view_fill_broken, .subject = &subject, .is_error = 1};
        access_view_send(out, event->call.ticket.conn, &broken);
        return;
    }
    if (event->outcome == ACCESS_WAITS) return;
    subject.asker = access_view_who(&world, &event->call);
    rows_reply reply = access_view_reply_for(event, &subject, tail_bytes);
    access_view_send(out, event->call.ticket.conn, &reply);
}

void access_view_on_acts_asked(const ev_view *view, const ev_head *head, const acts_asked *event, ev_out *out) {
    const access_view_pending *pending = access_view_read_pending(view);
    if (pending == NULL || !access_view_answers_act(pending, head, event)) return;
    access_view_subject subject = {.number = head->seq};
    rows_reply reply = {.fill = access_view_fill_waits, .subject = &subject, .is_error = 0};
    access_view_send(out, pending->conn, &reply);
}

void access_view_on_looks_noted(const ev_view *view, const ev_head *head, const looks_noted *event, ev_out *out) {
    const access_view_pending *pending = access_view_read_pending(view);
    if (pending == NULL || !access_view_answers_look(pending, event)) return;
    access_answered info = {.number = event->event, .first = event->system, .second = event->answer};
    uint8_t is_error = event->answer == LOOKS_OPENED || event->answer == LOOKS_SHAPE_ONLY ? 0 : 1;
    access_view_subject subject = {.answered = &info, .number = head->seq};
    rows_reply reply = {.fill = access_view_fill_look, .subject = &subject, .is_error = is_error};
    access_view_send(out, pending->conn, &reply);
}
