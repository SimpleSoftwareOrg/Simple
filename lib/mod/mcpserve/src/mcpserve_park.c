#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

enum { NAME_ROOM = CALLER_NAME_MAX + 1, MICROSECONDS_PER_SECOND = 1000000 };

static const char empty_text[] = "";

void mcpserve_answer_taking(mcpserve_work *work, const mcpserve_taking *call, uint8_t failed, core_str_t text) {
    mcpwrap_reply reply = {*call->request, core_buf_str(&work->id_text), work->wrap.family, work->wrap.action, 1u,
                           failed, {0}, text};
    (void)mcpserve_send_reply(work, &reply);
}

static void answer_failed(mcpserve_work *work, const mcpserve_taking *call) {
    mcpserve_answer_taking(work, call, 1u, (core_str_t){empty_text, 0});
}

static int64_t due_of(const ev_head *head) {
    const int64_t wait_us = (int64_t)MCPSERVE_WAIT_S * MICROSECONDS_PER_SECOND;
    if (!ev_time_known(head) || head->time_us > INT64_MAX - wait_us) return 0;
    return head->time_us + wait_us;
}

static mcpserve_pending pending_of(const mcpserve_work *work, const mcpserve_taking *call, uint8_t state) {
    mcpserve_pending pending;
    memset(&pending, 0, sizeof pending);
    pending.conn = work->conn;
    pending.due_us = due_of(work->head);
    pending.family = call->family;
    pending.action = call->action;
    pending.tool = call->tool;
    pending.state = state;
    pending.reader = call->reader;
    pending.headers = call->event->headers;
    return pending;
}

static bool table_room(const mcpserve_work *work) {
    return mcpserve_call_of(work->calls, work->conn) >= MCPSERVE_CALLS_MAX &&
           mcpserve_call_free(work->calls) < MCPSERVE_CALLS_MAX;
}

static bool take_lengths(const core_str_t *parts, mcpserve_pending *pending) {
    uint64_t sum = 0;
    for (uint32_t part = 0; part < MCPSERVE_STORED_PARTS; part++) sum += parts[part].len;
    return sum <= MCPSERVE_PENDING_TAIL_MAX && parts[MCPSERVE_PART_ARGS].len <= CALL_ARGS_MAX &&
           core_narrow_u16(parts[MCPSERVE_PART_ID].len, &pending->id_bytes) &&
           core_narrow_u16(parts[MCPSERVE_PART_VERSION].len, &pending->version_bytes) &&
           core_narrow_u16(parts[MCPSERVE_PART_METHOD].len, &pending->method_bytes) &&
           core_narrow_u16(parts[MCPSERVE_PART_NAME].len, &pending->name_bytes) &&
           core_narrow_u16(parts[MCPSERVE_PART_EMAIL].len, &pending->email_bytes) &&
           core_narrow_u32(parts[MCPSERVE_PART_ARGS].len, &pending->args_bytes);
}

static void stored_parts(const mcpserve_work *work, const mcpserve_taking *call, core_str_t *parts) {
    parts[MCPSERVE_PART_ID] = core_buf_str(&work->id_text);
    parts[MCPSERVE_PART_VERSION] = call->parts->version;
    parts[MCPSERVE_PART_METHOD] = call->parts->method;
    parts[MCPSERVE_PART_NAME] = call->parts->name;
    parts[MCPSERVE_PART_EMAIL] = (core_str_t){empty_text, 0};
    parts[MCPSERVE_PART_ARGS] = (core_str_t){empty_text, 0};
}

void mcpserve_send_now(mcpserve_work *work, const mcpserve_taking *call, uint32_t person) {
    core_str_t parts[MCPSERVE_STORED_PARTS];
    mcpserve_dispatch dispatch = {work->conn, person, call->tool, call->caller, 0, core_buf_str(&work->args)};
    mcpserve_pending pending;
    stored_parts(work, call, parts);
    pending = pending_of(work, call, MCPSERVE_SENT);
    if (!table_room(work) || !take_lengths(parts, &pending) || !mcpserve_dispatch_possible(work, &dispatch)) {
        answer_failed(work, call);
        return;
    }
    if (!mcpserve_emit_envelope(work, &dispatch)) return;
    (void)mcpserve_emit_call(work, &pending, parts);
}

static bool someone_waits_on(const mcpserve_calls *calls, core_str_t email) {
    core_str_t other = {NULL, 0};
    uint32_t index = mcpserve_parked_next(calls, 0);
    while (index < MCPSERVE_CALLS_MAX) {
        if (mcpserve_parked_email(&calls->calls[index], &other) && caller_email_equal(other, email)) return true;
        index = mcpserve_parked_next(calls, calls->calls[index].opened_seq);
    }
    return false;
}

static bool write_ask_name(core_str_t email, uint8_t caller, core_buf_t *name) {
    const char *service = caller_service_name(caller);
    if (service[0] != '\0') {
        core_str_t text = core_str_from_cstr(service);
        if (text.len > CALLER_NAME_MAX) return false;
        core_buf_put_str(name, text);
        return !core_buf_overflow(name);
    }
    return caller_name(email, false, name);
}

void mcpserve_ask(mcpserve_work *work, core_str_t email, uint8_t caller) {
    char name_bytes[NAME_ROOM];
    core_buf_t name;
    caller_ask ask;
    unsigned char *tail = NULL;
    if (!core_buf_init(&name, name_bytes, sizeof name_bytes)) return;
    if (!write_ask_name(email, caller, &name) && !core_buf_init(&name, name_bytes, sizeof name_bytes)) {
        return;
    }
    memset(&ask, 0, sizeof ask);
    ask.conn = work->conn;
    ask.reader = caller_service_name(caller)[0] != '\0' ? 1u : 0u;
    if (!core_narrow_u16(email.len, &ask.email_bytes) || !core_narrow_u16(core_buf_len(&name), &ask.name_bytes)) return;
    tail = mcpserve_emit_ask(work->out, &ask, (uint32_t)ask.email_bytes + ask.name_bytes);
    if (tail == NULL) return;
    memcpy(tail, email.ptr, ask.email_bytes);
    if (ask.name_bytes > 0u) memcpy(tail + ask.email_bytes, name_bytes, ask.name_bytes);
    ev_commit(work->out);
}

void mcpserve_park(mcpserve_work *work, const mcpserve_taking *call) {
    core_str_t parts[MCPSERVE_STORED_PARTS];
    mcpserve_pending pending;
    bool asked = someone_waits_on(work->calls, call->email);
    stored_parts(work, call, parts);
    parts[MCPSERVE_PART_EMAIL] = call->email;
    parts[MCPSERVE_PART_ARGS] = core_buf_str(&work->args);
    pending = pending_of(work, call, MCPSERVE_PARKED);
    if (!table_room(work) || !take_lengths(parts, &pending) || call->email.len > CALLER_EMAIL_MAX) {
        answer_failed(work, call);
        return;
    }
    if (!mcpserve_emit_call(work, &pending, parts)) return;
    if (!asked) mcpserve_ask(work, call->email, call->caller);
}

