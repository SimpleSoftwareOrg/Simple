#include <string.h>

#include "systems/inbox/mail/inbox_ask/src/inbox_ask_internal.h"

typedef struct inbox_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} inbox_ask_work;

static bool inbox_ask_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0U) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool inbox_ask_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1U || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool inbox_ask_owner_only(uint16_t tool) {
    return tool >= MAIL_INBOX_TOOL_REPLY_REWRITE && tool <= MAIL_INBOX_TOOL_AUDIT;
}

static bool inbox_ask_authorize(inbox_ask_run *run) {
    if (run->caller.caller_class != CALL_CALLER_PERSON || run->caller.person == 0U || !run->caller.active ||
        run->caller.role == INBOX_VIEW_ROLE_NONE) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_REFUSED, MAIL_INBOX_AUDIT_REFUSED, 0U);
        return false;
    }
    if (run->caller.role != INBOX_VIEW_ROLE_OWNER &&
        !inbox_view_has_grant(run->access, run->caller.person, NULL, run->now_utc)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_NOT_FOUND, MAIL_INBOX_AUDIT_REFUSED, 0U);
        return false;
    }
    if (run->caller.role != INBOX_VIEW_ROLE_OWNER && inbox_ask_owner_only(run->call->ticket.tool)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_OWNER_ONLY, MAIL_INBOX_AUDIT_REFUSED, 0U);
        return false;
    }
    return true;
}

static bool inbox_ask_open_args(inbox_ask_work *work, const call_request *event, const ev_view *view,
                                inbox_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != event->args_bytes || (tail_bytes > 0U && tail == NULL)) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void inbox_ask_dispatch_reply(inbox_ask_run *run, uint16_t tool) {
    if (tool == MAIL_INBOX_TOOL_REPLY_DRAFT) inbox_ask_handle_draft(run, false);
    else if (tool == MAIL_INBOX_TOOL_REPLY_DRAFT_MODEL) inbox_ask_handle_draft(run, true);
    else if (tool == MAIL_INBOX_TOOL_REPLY_REWRITE) inbox_ask_handle_rewrite(run);
    else if (tool == MAIL_INBOX_TOOL_REPLY_APPROVE) inbox_ask_handle_approve(run);
    else if (tool == MAIL_INBOX_TOOL_REPLY_WITHDRAW) inbox_ask_handle_withdraw(run);
    else inbox_ask_handle_resolve(run);
}

static void inbox_ask_dispatch_tool(inbox_ask_run *run, uint16_t tool) {
    if (tool == MAIL_INBOX_TOOL_WAITING) inbox_ask_handle_waiting(run);
    else if (tool == MAIL_INBOX_TOOL_GET) inbox_ask_handle_get(run);
    else if (tool == MAIL_INBOX_TOOL_SEEN) inbox_ask_handle_mark(run, false);
    else if (tool == MAIL_INBOX_TOOL_DISMISS) inbox_ask_handle_mark(run, true);
    else if (tool == MAIL_INBOX_TOOL_AUDIT) inbox_ask_handle_audit(run);
    else inbox_ask_dispatch_reply(run, tool);
}

static bool inbox_ask_state_ready(const inbox_ask_run *run) {
    if (run->messages == NULL || run->replies == NULL || run->roles == NULL) return false;
    return run->access != NULL && run->audit != NULL;
}

static void inbox_ask_run_call(inbox_ask_run *run, inbox_ask_work *work, const ev_view *view,
                               inbox_ask_scratch *scratch) {
    if (!inbox_ask_state_ready(run) || scratch == NULL) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_BROKEN, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    if (run->call->ticket.tool >= MAIL_INBOX_ASK_TOOLS) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_UNKNOWN_TOOL, MAIL_INBOX_AUDIT_REFUSED, 0U);
        return;
    }
    run->caller = inbox_view_caller_of(run->roles, &run->call->ticket);
    if (!inbox_ask_authorize(run)) return;
    if (!inbox_ask_open_args(work, run->call, view, scratch)) {
        inbox_ask_set_outcome(run, MAIL_INBOX_OUTCOME_INVALID, MAIL_INBOX_AUDIT_INVALID, 0U);
        return;
    }
    inbox_ask_dispatch_tool(run, run->call->ticket.tool);
}

static void inbox_ask_init_records(const call_request *event, mail_inbox_answered *ans,
                                   mail_inbox_viewed *viewed) {
    static const uint8_t action_map[MAIL_INBOX_ASK_TOOLS] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    uint8_t action = event->ticket.tool < MAIL_INBOX_ASK_TOOLS ? action_map[event->ticket.tool] : 0U;
    *ans = (mail_inbox_answered){.call = *event, .action = action, .outcome = MAIL_INBOX_OUTCOME_INVALID};
    *viewed = (mail_inbox_viewed){.conn = event->ticket.conn, .person = event->ticket.person,
                                  .action = action, .outcome = MAIL_INBOX_AUDIT_INVALID,
                                  .caller = event->ticket.caller};
}

void inbox_ask_on_call_asked(const ev_view *view, const ev_head *head,
                             const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    inbox_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    inbox_ask_work work;
    int64_t secs = head->time_us / 1000000;
    mail_inbox_answered ans;
    mail_inbox_viewed viewed;
    inbox_ask_run run;
    if (!inbox_ask_ticket_valid(event) || !inbox_ask_address_own(view, event)) return;
    if (event->ticket.tool >= MAIL_INBOX_ASK_TOOLS && event->ticket.tool < MAIL_INBOX_TOOLS) return;
    inbox_ask_init_records(event, &ans, &viewed);
    run = (inbox_ask_run){.call = event, .messages = inbox_ask_read_messages(view),
                          .replies = inbox_ask_read_replies(view), .roles = inbox_ask_read_roles(view),
                          .access = inbox_ask_read_access(view), .audit = inbox_ask_read_audit(view),
                          .reader = &work.reader, .answer = &ans, .viewed = &viewed, .out = out,
                          .now_utc = head->time_us % 1000000 < 0 ? secs - 1 : secs};
    inbox_ask_run_call(&run, &work, view, scratch_bytes < sizeof *scratch ? NULL : scratch);
    (void)inbox_ask_emit_inbox_viewed(out, &viewed);
    (void)inbox_ask_emit_inbox_answered(out, &ans);
}
