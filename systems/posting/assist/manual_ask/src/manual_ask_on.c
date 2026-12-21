#include <string.h>

#include "systems/posting/assist/manual_ask/src/manual_ask_internal.h"

typedef struct manual_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} manual_ask_work;

static bool manual_ask_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0u) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool manual_ask_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool manual_ask_load_facts(const ev_view *view, ev_out *out, manual_ask_run *run) {
    uint32_t room_bytes = 0u;
    run->scratch = ev_scratch(out, &room_bytes);
    run->facts = (manual_ask_facts){
        .state = manual_ask_read_state(view),
        .manual = manual_ask_read_manual(view),
        .owners = manual_ask_read_owners(view),
        .content = manual_ask_read_content(view),
    };
    if (run->scratch == NULL || room_bytes < sizeof *run->scratch) return false;
    return run->facts.state != NULL && run->facts.manual != NULL &&
           run->facts.owners != NULL && run->facts.content != NULL;
}

static bool manual_ask_is_read(uint8_t action) {
    return action == ASSIST_MANUAL_ACTION_LIST || action == ASSIST_MANUAL_ACTION_PACK;
}

static bool manual_ask_authorize(const manual_ask_run *run) {
    const call_ticket *ticket = &run->call->ticket;
    uint8_t role;
    if (ticket->caller != CALL_CALLER_PERSON || ticket->person == 0u) return false;
    if (desk_setup_is_owner(run->facts.owners, ticket)) return true;
    if (manual_ask_is_approver(run->facts.state, ticket->person)) return true;
    role = manual_ask_role_of(run->facts.state, ticket->person);
    return manual_ask_is_read(run->action) ? role >= POSTING_ROLE_READER : role >= POSTING_ROLE_EDITOR;
}

static bool manual_ask_open_reader(manual_ask_work *work, const ev_view *view, manual_ask_run *run) {
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&work->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&work->text, run->scratch->text, sizeof run->scratch->text);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void manual_ask_dispatch_action(const manual_ask_run *run) {
    if (run->action == ASSIST_MANUAL_ACTION_LIST) { manual_ask_do_list(run); return; }
    if (run->action == ASSIST_MANUAL_ACTION_PACK) { manual_ask_do_pack(run); return; }
    if (run->action == ASSIST_MANUAL_ACTION_POSTED) { manual_ask_do_posted(run); return; }
    manual_ask_do_skip(run);
}

static bool manual_ask_check_gate(const manual_ask_run *run) {
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_NOT_ALLOWED};
    if (!manual_ask_authorize(run)) {
        manual_ask_refuse(run, NULL, "not_allowed", &audit);
        return false;
    }
    if (run->now_utc <= 0) {
        audit.reason = MANUAL_ASK_REASON_UNAVAILABLE;
        manual_ask_refuse(run, NULL, "unavailable", &audit);
        return false;
    }
    return true;
}

static void manual_ask_dispatch_call(const ev_view *view, manual_ask_run *run, manual_ask_work *work) {
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS};
    if (!manual_ask_load_facts(view, run->out, run)) { manual_ask_reply_broken(run->call, run->out, run->action); return; }
    if (!manual_ask_check_gate(run)) return;
    if (!manual_ask_open_reader(work, view, run)) { manual_ask_refuse(run, NULL, "invalid_argument", &audit); return; }
    manual_ask_dispatch_action(run);
}

void manual_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    manual_ask_work work;
    manual_ask_run run;
    uint8_t action = ASSIST_MANUAL_ACTION_UNKNOWN;
    if (view == NULL || head == NULL || event == NULL || out == NULL) return;
    if (!manual_ask_ticket_valid(event) || !manual_ask_address_own(view, event)) return;
    if (event->ticket.tool < ASSIST_MANUAL_TOOL_FIRST || event->ticket.tool > ASSIST_MANUAL_TOOL_LAST) return;
    (void)manual_ask_narrow_u8(event->ticket.tool - ASSIST_MANUAL_TOOL_FIRST, &action);
    run = (manual_ask_run){.call = event, .out = out, .now_utc = manual_ask_now_utc(head), .action = action};
    manual_ask_dispatch_call(view, &run, &work);
}

void manual_ask_on_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event,
                               ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    (void)out;
}
