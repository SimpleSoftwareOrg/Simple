#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/mail/mail_link/src/mail_link_internal.h"

typedef struct mail_link_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} mail_link_work;

static bool mail_link_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0U) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool mail_link_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1U || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool mail_link_authorize(mail_link_run *run) {
    if (run->caller.caller_class != CALL_CALLER_PERSON || run->caller.person == 0U ||
        !run->caller.active || run->caller.role == INBOX_VIEW_ROLE_NONE) {
        mail_link_reply(run, inbox_view_refused_text(), 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    if (run->caller.role != INBOX_VIEW_ROLE_OWNER) {
        mail_link_reply(run, "Refused: owner access is required.\n", 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    return true;
}

static bool mail_link_open_args(mail_link_work *work, const call_request *event, const ev_view *view,
                                mail_link_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != event->args_bytes || (tail_bytes > 0U && tail == NULL)) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static bool mail_link_state_ready(const mail_link_run *run) {
    if (run->messages == NULL || run->roles == NULL || run->access == NULL) return false;
    return run->audit != NULL && run->scratch != NULL;
}

static void mail_link_run_call(mail_link_run *run, mail_link_work *work, const ev_view *view) {
    if (!mail_link_state_ready(run)) {
        mail_link_reply(run, "Error: inbox link state unavailable.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->caller = inbox_view_caller_of(run->roles, &run->call->ticket);
    if (!mail_link_authorize(run)) return;
    if (!mail_link_open_args(work, run->call, view, run->scratch)) {
        mail_link_reply(run, "Invalid: malformed JSON arguments.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    if (run->call->ticket.tool == MAIL_INBOX_TOOL_LINK_THREAD_PERSON) mail_link_handle_link(run);
    else mail_link_handle_unlink(run);
}

static uint8_t mail_link_action_of(uint16_t tool) {
    if (tool == MAIL_INBOX_TOOL_LINK_THREAD_PERSON) return MAIL_LINK_ACTION_LINK;
    if (tool == MAIL_INBOX_TOOL_UNLINK_THREAD_PERSON) return MAIL_LINK_ACTION_UNLINK;
    return MAIL_LINK_ACTION_NONE;
}

static bool mail_link_own_tool(uint16_t tool) {
    return tool == MAIL_INBOX_TOOL_LINK_THREAD_PERSON || tool == MAIL_INBOX_TOOL_UNLINK_THREAD_PERSON;
}

static void mail_link_init_viewed(const call_request *event, mail_link_viewed *viewed) {
    *viewed = (mail_link_viewed){.conn = event->ticket.conn, .person = event->ticket.person,
        .action = mail_link_action_of(event->ticket.tool), .outcome = MAIL_INBOX_AUDIT_INVALID,
        .caller = event->ticket.caller};
}

void mail_link_on_call_asked(const ev_view *view, const ev_head *head,
                             const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    mail_link_scratch *scratch = ev_scratch(out, &scratch_bytes);
    mail_link_work work;
    int64_t secs = head->time_us / CORE_MICROS_PER_SECOND;
    mail_link_viewed viewed;
    mail_link_run run;
    if (!mail_link_ticket_valid(event) || !mail_link_address_own(view, event)) return;
    if (!mail_link_own_tool(event->ticket.tool)) return;
    mail_link_init_viewed(event, &viewed);
    run = (mail_link_run){.call = event, .messages = mail_link_read_messages(view),
        .roles = mail_link_read_roles(view), .access = mail_link_read_access(view),
        .audit = mail_link_read_audit(view), .reader = &work.reader, .viewed = &viewed, .out = out,
        .now_utc = head->time_us % CORE_MICROS_PER_SECOND < 0 ? secs - 1 : secs,
        .scratch = scratch_bytes < sizeof *scratch ? NULL : scratch};
    mail_link_run_call(&run, &work, view);
    mail_link_emit_viewed(out, &viewed);
}
