#include <string.h>

#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

typedef struct posting_setup_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} posting_setup_work;

typedef void (*posting_setup_tool_fn)(posting_setup_run *run);

static const posting_setup_tool_fn POSTING_SETUP_HANDLERS[POSTING_SETUP_ACTUAL_TOOLS] = {
    posting_setup_do_show, posting_setup_do_channel, posting_setup_do_desc, posting_setup_do_route,
    posting_setup_do_route_ids, posting_setup_do_image_base, posting_setup_do_limits,
    posting_setup_do_editors, posting_setup_do_approvers, posting_setup_do_rule};

static const uint8_t POSTING_SETUP_KIND_MAP[POSTING_SETUP_ACTUAL_TOOLS] = {
    POSTING_SETUP_SET_SHOW, POSTING_SETUP_SET_CHANNEL, POSTING_SETUP_SET_DESC, POSTING_SETUP_SET_ROUTE,
    POSTING_SETUP_SET_ROUTE_IDS, POSTING_SETUP_SET_IMAGE_BASE, POSTING_SETUP_SET_LIMITS,
    POSTING_SETUP_SET_EDITOR, POSTING_SETUP_SET_APPROVER, POSTING_SETUP_SET_NONE};

static bool posting_setup_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0u) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool posting_setup_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool posting_setup_load_facts(const ev_view *view, ev_out *out, posting_setup_run *run) {
    uint32_t room = 0u;
    run->scratch = ev_scratch(out, &room);
    run->facts = (posting_setup_facts){
        .owners = posting_setup_read_owners(view),
        .access = posting_setup_read_access(view),
        .rules = posting_setup_read_rules(view),
        .drafting = posting_setup_read_drafting(view),
        .schedule = posting_setup_read_schedule(view),
        .content = posting_setup_read_content(view),
    };
    if (run->scratch == NULL || room < sizeof *run->scratch) return false;
    if (run->facts.owners == NULL || run->facts.access == NULL || run->facts.rules == NULL) return false;
    return run->facts.drafting != NULL && run->facts.schedule != NULL && run->facts.content != NULL;
}

static bool posting_setup_open_reader(posting_setup_work *work, const ev_view *view, posting_setup_run *run) {
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&work->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&work->text, run->scratch->text, sizeof run->scratch->text - 1u);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static bool posting_setup_check_owner_gate(posting_setup_run *run) {
    if (run->call->ticket.caller != CALL_CALLER_PERSON || run->call->ticket.person == 0u) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_CALLER,
                                  "Refused: only an active owner signed in as a person may change posting settings.\n");
        return false;
    }
    if (!posting_setup_is_owner(run->facts.owners, &run->call->ticket)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_NOT_OWNER,
                                  "Refused: only an active owner may use posting setup actions.\n");
        return false;
    }
    return true;
}

static bool posting_setup_gate_call(const ev_view *view, posting_setup_run *run, uint16_t slot) {
    if (!posting_setup_load_facts(view, run->out, run)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_UNAVAILABLE,
                                  "Refused: posting setup is unavailable; nothing was changed.\n");
        return false;
    }
    if (slot >= POSTING_SETUP_ACTUAL_TOOLS) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: this setup action is not defined in this build.\n");
        return false;
    }
    run->setting = POSTING_SETUP_KIND_MAP[slot];
    return posting_setup_check_owner_gate(run);
}

static void posting_setup_dispatch(const ev_view *view, posting_setup_run *run, posting_setup_work *work) {
    uint16_t slot = 0u;
    (void)posting_setup_narrow_u16(run->action - EDITORIAL_SETUP_TOOL_FIRST, &slot);
    if (!posting_setup_gate_call(view, run, slot)) return;
    if (!posting_setup_open_reader(work, view, run)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: arguments are not valid JSON object.\n");
        return;
    }
    POSTING_SETUP_HANDLERS[slot](run);
}

void posting_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    posting_setup_work work;
    posting_setup_run run;
    (void)head;
    if (view == NULL || event == NULL || out == NULL) return;
    if (!posting_setup_ticket_valid(event) || !posting_setup_address_own(view, event)) return;
    if (event->ticket.tool < EDITORIAL_SETUP_TOOL_FIRST || event->ticket.tool > EDITORIAL_SETUP_TOOL_LAST) return;
    memset(&run, 0, sizeof run);
    run.call = event;
    run.out = out;
    run.action = event->ticket.tool;
    posting_setup_dispatch(view, &run, &work);
}
