#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

static const char empty_text[] = "";

static bool stored_request(const mcpserve_call *call, mcpserve_stored *stored, mcp_in_t *request) {
    mcpserve_parts parts = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}, {empty_text, 0}};
    const mcpserve_pending *pending = &call->pending;
    if (!mcpserve_call_parts(call, stored)) return false;
    if (mcpserve_headers_damaged(pending->headers, pending->version_bytes, pending->method_bytes, pending->name_bytes)) {
        return false;
    }
    parts.version = stored->parts[MCPSERVE_PART_VERSION];
    parts.method = stored->parts[MCPSERVE_PART_METHOD];
    parts.name = stored->parts[MCPSERVE_PART_NAME];
    *request = mcpserve_request_of(pending->headers, &parts);
    return true;
}

bool mcpserve_answer_stored(mcpserve_work *work, const mcpserve_call *call, uint8_t failed, core_str_t text) {
    mcpserve_stored stored;
    mcp_in_t request;
    served_list list = mcpserve_list_of(work);
    served_pair places = {0, 0};
    work->conn = call->pending.conn;
    if (!stored_request(call, &stored, &request) || !mcpserve_work_fresh(work) ||
        !served_build(&work->scratch->server, work->table, MCPSERVE_EVERY_SYSTEM, SERVED_EVERY_ACTION) ||
        !served_places_of(&list, (served_pair){call->pending.family, call->pending.action}, &places)) {
        return mcpserve_send_bare(work, MCPSERVE_STATUS_FAILED);
    }
    mcpwrap_reply reply = {request, stored.parts[MCPSERVE_PART_ID], places.family, places.action, 1u, failed, {0}, text};
    return mcpserve_send_reply(work, &reply);
}

static uint8_t stored_caller_of(uint8_t reader) {
    if (reader == MCPSERVE_CALLER_PERSON) return CALL_CALLER_PERSON;
    if (reader == MCPSERVE_CALLER_READER) return CALL_CALLER_READER;
    if (reader == MCPSERVE_CALLER_DESK) return CALL_CALLER_DESK;
    if (reader == MCPSERVE_CALLER_INBOX) return CALL_CALLER_INBOX;
    return 0u;
}

static uint8_t parked_service_caller(const mcpserve_work *work, const mcpserve_call *call) {
    const declare_table *front = mcpserve_read_front(work->view);
    uint8_t caller = stored_caller_of(call->pending.reader);
    core_str_t name = {NULL, 0};
    if (caller < CALL_CALLER_READER || call->pending.tool >= ENDPOINTS_TOOLS_MAX) return 0u;
    if (!served_text(work->table, work->table->menu.tools[call->pending.tool].name, &name)) return 0u;
    if (declare_service_may_as(front, caller, name) || declare_service_system_refuses(front, name)) return caller;
    return 0u;
}

static void answer_refused(mcpserve_work *work, const mcpserve_call *call, uint32_t person, uint8_t failed) {
    mcpserve_resumed resumed = {call->pending.conn, person, MCPSERVE_RESUMED_REFUSED, {0}};
    core_str_t text = failed != 0u ? (core_str_t){empty_text, 0} : caller_refuse_action().refusal;
    if (mcpserve_answer_stored(work, call, failed, text)) (void)mcpserve_emit_resumed(work->out, &resumed);
}

void mcpserve_resume(mcpserve_work *work, uint32_t index, uint32_t person) {
    const mcpserve_call *call = &work->calls->calls[index];
    mcpserve_stored stored;
    bool sound = mcpserve_call_parts(call, &stored);
    uint8_t caller = call->pending.reader != MCPSERVE_CALLER_PERSON ? parked_service_caller(work, call) : CALL_CALLER_PERSON;
    mcpserve_dispatch dispatch = {call->pending.conn, person, call->pending.tool, caller, 0, {empty_text, 0}};
    mcpserve_resumed resumed = {call->pending.conn, person, MCPSERVE_RESUMED_SENT, {0}};
    work->conn = call->pending.conn;
    work->moved = index;
    if (!sound) {
        answer_refused(work, call, person, 1u);
        return;
    }
    if (caller == 0u) {
        answer_refused(work, call, person, 0u);
        return;
    }
    dispatch.args = stored.parts[MCPSERVE_PART_ARGS];
    if (!mcpserve_dispatch_possible(work, &dispatch)) {
        answer_refused(work, call, person, 1u);
        return;
    }
    if (mcpserve_emit_envelope(work, &dispatch) && mcpserve_emit_resumed(work->out, &resumed)) work->moved_sent = 1;
}

static bool email_of(const ev_view *view, uint16_t email_bytes, core_str_t *email) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    if (tail == NULL || bytes != email_bytes || bytes == 0u || bytes > CALLER_EMAIL_MAX) return false;
    *email = (core_str_t){(const char *)tail, bytes};
    return true;
}

static uint32_t parked_on(const mcpserve_calls *calls, core_str_t email, uint64_t after) {
    core_str_t other = {NULL, 0};
    uint32_t index = mcpserve_parked_next(calls, after);
    while (index < MCPSERVE_CALLS_MAX) {
        if (mcpserve_parked_email(&calls->calls[index], &other) && caller_email_equal(other, email)) return index;
        index = mcpserve_parked_next(calls, calls->calls[index].opened_seq);
    }
    return MCPSERVE_CALLS_MAX;
}

static void ask_for_the_next(mcpserve_work *work, core_str_t email, uint64_t after) {
    uint32_t index = parked_on(work->calls, email, after);
    const mcpserve_call *call;
    uint8_t caller = 0;
    if (index >= MCPSERVE_CALLS_MAX) return;
    call = &work->calls->calls[index];
    caller = stored_caller_of(call->pending.reader);
    if (caller == 0u) return;
    work->conn = call->pending.conn;
    mcpserve_ask(work, email, caller);
}

void mcpserve_on_known(const ev_view *view, const ev_head *head, const caller_known *event, ev_out *out) {
    mcpserve_work work;
    core_str_t email = {NULL, 0};
    uint32_t index = MCPSERVE_CALLS_MAX;
    if (event->person == 0u || !email_of(view, event->email_bytes, &email)) return;
    if (mcpserve_work_open(&work, view, head, out)) index = parked_on(work.calls, email, 0);
    if (index < MCPSERVE_CALLS_MAX) {
        mcpserve_resume(&work, index, event->person);
        ask_for_the_next(&work, email, work.calls->calls[index].opened_seq);
    }
    mcpserve_post_known(&work, email);
}

static core_str_t refusal_of(uint8_t reason) {
    if (reason < CALLER_BAD_EMAIL || reason > CALLER_NOT_ADDED) reason = CALLER_NOT_ADDED;
    return core_str_from_cstr(caller_refusal_text(reason));
}

void mcpserve_on_refused(const ev_view *view, const ev_head *head, const caller_refused *event, ev_out *out) {
    mcpserve_work work;
    core_str_t email = {NULL, 0};
    uint32_t index = MCPSERVE_CALLS_MAX;
    mcpserve_resumed resumed = {0, 0, MCPSERVE_RESUMED_REFUSED, {0}};
    if (!email_of(view, event->email_bytes, &email) || !mcpserve_work_open(&work, view, head, out)) return;
    index = parked_on(work.calls, email, 0);
    while (index < MCPSERVE_CALLS_MAX) {
        const mcpserve_call *call = &work.calls->calls[index];
        resumed.conn = call->pending.conn;
        if (!mcpserve_answer_stored(&work, call, 0, refusal_of(event->reason))) return;
        if (!mcpserve_emit_resumed(out, &resumed)) return;
        index = parked_on(work.calls, email, call->opened_seq);
    }
}

void mcpserve_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    mcpserve_work work;
    core_str_t email = {NULL, 0};
    uint32_t index = MCPSERVE_CALLS_MAX;
    if (mcpserve_work_open(&work, view, head, out)) index = mcpserve_parked_next(work.calls, 0);
    while (index < MCPSERVE_CALLS_MAX) {
        const mcpserve_call *call = &work.calls->calls[index];
        uint32_t person = 0;
        if (!mcpserve_call_ends_at(call, event) && mcpserve_parked_email(call, &email)) {
            person = mcpserve_person_of(mcpserve_read_emails(view), email);
        }
        if (person != 0u) {
            mcpserve_resume(&work, index, person);
            break;
        }
        index = mcpserve_parked_next(work.calls, call->opened_seq);
    }
    mcpserve_post_tick(&work, event);
}
