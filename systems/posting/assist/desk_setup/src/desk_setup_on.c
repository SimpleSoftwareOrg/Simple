#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/assist/desk_setup/src/desk_setup_internal.h"

typedef struct desk_setup_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} desk_setup_work;

typedef void (*desk_setup_tool_fn)(desk_setup_run *run);

static const desk_setup_tool_fn DESK_SETUP_HANDLERS[DESK_SETUP_TOOL_COUNT] = {
    desk_setup_do_show,
    desk_setup_do_caller,
    desk_setup_do_site,
    desk_setup_do_lease,
    desk_setup_do_playbook,
};

static const uint8_t DESK_SETUP_KIND_MAP[DESK_SETUP_TOOL_COUNT] = {
    DESK_SETUP_SET_SHOW,
    DESK_SETUP_SET_CALLER,
    DESK_SETUP_SET_SITE,
    DESK_SETUP_SET_LEASE,
    DESK_SETUP_SET_PLAYBOOK,
};

static bool desk_setup_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0u) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool desk_setup_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1u || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool desk_setup_load_facts(const ev_view *view, ev_out *out, desk_setup_run *run) {
    uint32_t room = 0u;
    run->scratch = ev_scratch(out, &room);
    run->facts = (desk_setup_facts){
        .owners = desk_setup_read_owners(view),
        .ask = desk_setup_read_ask(view),
        .jobs = desk_setup_read_jobs(view),
    };
    if (run->scratch == NULL || room < sizeof *run->scratch) return false;
    return run->facts.owners != NULL && run->facts.ask != NULL && run->facts.jobs != NULL;
}

static bool desk_setup_open_reader(desk_setup_work *work, const ev_view *view, desk_setup_run *run) {
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != run->call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, run->scratch->arena);
    core_buf_start(&work->text, run->scratch->text, sizeof run->scratch->text - 1u);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static bool desk_setup_check_owner_gate(desk_setup_run *run) {
    if (run->call->ticket.caller != CALL_CALLER_PERSON || run->call->ticket.person == 0u) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_REFUSED, DESK_SETUP_REASON_CALLER,
                               "Refused: only an active owner signed in as a person may change desk settings.\n");
        return false;
    }
    if (!desk_setup_is_owner(run->facts.owners, &run->call->ticket)) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_REFUSED, DESK_SETUP_REASON_NOT_OWNER,
                               "Refused: only an active owner may use desk setup actions.\n");
        return false;
    }
    return true;
}

static bool desk_setup_gate_call(const ev_view *view, desk_setup_run *run, uint16_t slot) {
    if (!desk_setup_load_facts(view, run->out, run)) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_REFUSED, DESK_SETUP_REASON_UNAVAILABLE,
                               "Refused: desk setup is unavailable; nothing was changed.\n");
        return false;
    }
    if (slot >= DESK_SETUP_TOOL_COUNT) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_REFUSED, DESK_SETUP_REASON_BAD_ARGS,
                               "Refused: unknown desk setup action.\n");
        return false;
    }
    run->setting = DESK_SETUP_KIND_MAP[slot];
    return desk_setup_check_owner_gate(run);
}

void desk_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    desk_setup_work work;
    desk_setup_run run = {.call = event, .out = out};
    uint16_t slot;
    (void)head;
    if (view == NULL || event == NULL || out == NULL) return;
    if (!desk_setup_ticket_valid(event) || !desk_setup_address_own(view, event)) return;
    if (event->ticket.tool < ASSIST_SETUP_TOOL_FIRST || event->ticket.tool > ASSIST_SETUP_TOOL_LAST) return;
    slot = core_at_most_u16(event->ticket.tool - ASSIST_SETUP_TOOL_FIRST, ASSIST_SETUP_TOOL_LAST - ASSIST_SETUP_TOOL_FIRST);
    run.action = event->ticket.tool;
    if (!desk_setup_gate_call(view, &run, slot)) return;
    if (!desk_setup_open_reader(&work, view, &run)) {
        desk_setup_finish_fail(&run, ASSIST_SETUP_OUTCOME_INVALID, DESK_SETUP_REASON_BAD_ARGS,
                               "Refused: arguments are not a valid JSON object.\n");
        return;
    }
    DESK_SETUP_HANDLERS[slot](&run);
}
