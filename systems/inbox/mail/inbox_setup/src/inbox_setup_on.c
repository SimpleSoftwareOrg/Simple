#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/mail/inbox_setup/src/inbox_setup_internal.h"

typedef struct inbox_setup_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} inbox_setup_work;

static bool inbox_setup_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0U) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool inbox_setup_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1U || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool inbox_setup_authorize(inbox_setup_run *run) {
    if (run->caller.caller_class != CALL_CALLER_PERSON || run->caller.person == 0U ||
        !run->caller.active || run->caller.role == INBOX_VIEW_ROLE_NONE) {
        inbox_setup_reply(run, inbox_view_refused_text(), 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    if (run->caller.role != INBOX_VIEW_ROLE_OWNER) {
        inbox_setup_reply(run, "Refused: owner access is required.\n", 1U, MAIL_INBOX_AUDIT_REFUSED);
        return false;
    }
    return true;
}

static bool inbox_setup_open_args(inbox_setup_work *work, const call_request *event, const ev_view *view,
                                  inbox_setup_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != event->args_bytes || (tail_bytes > 0U && tail == NULL)) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void inbox_setup_dispatch(inbox_setup_run *run, uint16_t tool) {
    if (tool == MAIL_INBOX_TOOL_SETTINGS) inbox_setup_handle_settings(run);
    else if (tool == MAIL_INBOX_TOOL_ACCESS_GRANT) inbox_setup_handle_grant(run);
    else if (tool == MAIL_INBOX_TOOL_ACCESS_REVOKE) inbox_setup_handle_revoke(run);
    else if (tool == MAIL_INBOX_TOOL_WINDOW_SET) inbox_setup_handle_window_set(run);
    else if (tool == MAIL_INBOX_TOOL_RETENTION_SET) inbox_setup_handle_retention_set(run);
    else inbox_setup_handle_erase_thread(run);
}

static bool inbox_setup_state_ready(const inbox_setup_run *run) {
    if (run->messages == NULL || run->replies == NULL || run->roles == NULL) return false;
    return run->access != NULL && run->audit != NULL && run->scratch != NULL;
}

static void inbox_setup_run_call(inbox_setup_run *run, inbox_setup_work *work, const ev_view *view) {
    if (!inbox_setup_state_ready(run)) {
        inbox_setup_reply(run, "Error: inbox setup state unavailable.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    run->caller = inbox_view_caller_of(run->roles, &run->call->ticket);
    if (!inbox_setup_authorize(run)) return;
    if (!inbox_setup_open_args(work, run->call, view, run->scratch)) {
        inbox_setup_reply(run, "Invalid: malformed JSON arguments.\n", 1U, MAIL_INBOX_AUDIT_INVALID);
        return;
    }
    inbox_setup_dispatch(run, run->call->ticket.tool);
}

static uint8_t inbox_setup_action_of(uint16_t tool) {
    uint32_t offset = (uint32_t)tool - MAIL_INBOX_ASK_TOOLS + 1U;
    uint8_t action = 0U;
    if (offset > MAIL_SETUP_ACTION_ERASE_THREAD) return MAIL_SETUP_ACTION_NONE;
    memcpy(&action, &offset, sizeof action);
    return action;
}

static void inbox_setup_init_viewed(const call_request *event, mail_setup_viewed *viewed) {
    *viewed = (mail_setup_viewed){.conn = event->ticket.conn, .person = event->ticket.person,
        .action = inbox_setup_action_of(event->ticket.tool), .outcome = MAIL_INBOX_AUDIT_INVALID,
        .caller = event->ticket.caller};
}

void inbox_setup_on_call_asked(const ev_view *view, const ev_head *head,
                               const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    inbox_setup_scratch *scratch = ev_scratch(out, &scratch_bytes);
    inbox_setup_work work;
    int64_t secs = head->time_us / CORE_MICROS_PER_SECOND;
    mail_setup_viewed viewed;
    inbox_setup_run run;
    if (!inbox_setup_ticket_valid(event) || !inbox_setup_address_own(view, event)) return;
    if (event->ticket.tool < MAIL_INBOX_ASK_TOOLS ||
        event->ticket.tool >= MAIL_INBOX_ASK_TOOLS + MAIL_INBOX_SETUP_TOOLS) return;
    inbox_setup_init_viewed(event, &viewed);
    run = (inbox_setup_run){.call = event, .messages = inbox_setup_read_messages(view),
        .replies = inbox_setup_read_replies(view), .roles = inbox_setup_read_roles(view),
        .access = inbox_setup_read_access(view), .audit = inbox_setup_read_audit(view),
        .reader = &work.reader, .viewed = &viewed, .out = out,
        .now_utc = head->time_us % CORE_MICROS_PER_SECOND < 0 ? secs - 1 : secs,
        .scratch = scratch_bytes < sizeof *scratch ? NULL : scratch};
    inbox_setup_run_call(&run, &work, view);
    inbox_setup_emit_viewed(out, &viewed);
}
