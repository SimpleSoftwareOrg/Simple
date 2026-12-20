#include <string.h>

#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"

typedef struct sources_setup_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} sources_setup_work;

static bool sources_setup_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0U) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool sources_setup_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1U || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool sources_setup_authorize(sources_setup_run *run) {
    if (run->caller.caller_class != CALL_CALLER_PERSON || run->caller.person == 0U ||
        !run->caller.active || run->caller.role == SOURCES_SETUP_ROLE_NONE) {
        sources_setup_reply(run, "Refused: caller not permitted.\n", 1U, SOURCES_SETUP_AUDIT_REFUSED);
        return false;
    }
    if (run->caller.role != SOURCES_SETUP_ROLE_OWNER) {
        sources_setup_reply(run, "Refused: owner access is required.\n", 1U, SOURCES_SETUP_AUDIT_REFUSED);
        return false;
    }
    return true;
}

static bool sources_setup_open_args(sources_setup_work *work, const call_request *event, const ev_view *view,
                                    sources_setup_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != event->args_bytes || (tail_bytes > 0U && tail == NULL)) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void sources_setup_dispatch(sources_setup_run *run, uint16_t tool) {
    if (tool == SOURCES_SETUP_TOOL_SETTINGS) sources_setup_handle_settings(run);
    else if (tool == SOURCES_SETUP_TOOL_SOURCE_SET) sources_setup_handle_source_set(run);
    else if (tool == SOURCES_SETUP_TOOL_CALLER_ADD) sources_setup_handle_caller(run, true);
    else sources_setup_handle_caller(run, false);
}

static bool sources_setup_state_ready(const sources_setup_run *run) {
    if (run->telegram == NULL || run->reviews == NULL || run->hooks == NULL || run->submit == NULL) return false;
    return run->roles != NULL && run->audit != NULL && run->config != NULL && run->scratch != NULL;
}

static void sources_setup_run_call(sources_setup_run *run, sources_setup_work *work, const ev_view *view) {
    if (!sources_setup_state_ready(run)) {
        sources_setup_reply(run, "Error: sources setup state unavailable.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    run->caller = sources_setup_caller_of(run->roles, &run->call->ticket);
    if (!sources_setup_authorize(run)) return;
    if (!sources_setup_open_args(work, run->call, view, run->scratch)) {
        sources_setup_reply(run, "Invalid: malformed JSON arguments.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    sources_setup_dispatch(run, run->call->ticket.tool);
}

static uint8_t sources_setup_action_of(uint16_t tool) {
    uint32_t offset = (uint32_t)tool - SOURCES_SUBMIT_ASK_TOOLS + 1U;
    uint8_t action = 0U;
    if (offset > SOURCES_SETUP_ACTION_CALLER_REMOVE) return SOURCES_SETUP_ACTION_NONE;
    memcpy(&action, &offset, sizeof action);
    return action;
}

static void sources_setup_init_viewed(const call_request *event, sources_setup_viewed *viewed) {
    *viewed = (sources_setup_viewed){.conn = event->ticket.conn, .person = event->ticket.person,
        .action = sources_setup_action_of(event->ticket.tool), .outcome = SOURCES_SETUP_AUDIT_INVALID,
        .caller = event->ticket.caller};
}

void sources_setup_on_call_asked(const ev_view *view, const ev_head *head,
                                 const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    sources_setup_scratch *scratch = ev_scratch(out, &scratch_bytes);
    sources_setup_work work;
    sources_setup_viewed viewed;
    sources_setup_run run;
    (void)head;
    if (!sources_setup_ticket_valid(event) || !sources_setup_address_own(view, event)) return;
    if (event->ticket.tool < SOURCES_SUBMIT_ASK_TOOLS || event->ticket.tool >= SOURCES_SUBMIT_TOOLS) return;
    sources_setup_init_viewed(event, &viewed);
    run = (sources_setup_run){.call = event, .telegram = sources_setup_read_telegram(view),
        .reviews = sources_setup_read_reviews(view), .hooks = sources_setup_read_hooks(view),
        .submit = sources_setup_read_submit(view), .roles = sources_setup_read_roles(view),
        .audit = sources_setup_read_audit(view), .config = sources_setup_read_config(view),
        .reader = &work.reader, .viewed = &viewed, .out = out,
        .scratch = scratch_bytes < sizeof *scratch ? NULL : scratch};
    sources_setup_run_call(&run, &work, view);
    (void)sources_setup_emit_viewed(out, &viewed);
}
