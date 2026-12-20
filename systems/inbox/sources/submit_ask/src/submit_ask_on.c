#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/submit_ask/src/submit_ask_internal.h"

typedef struct submit_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} submit_ask_work;

static bool submit_ask_ticket_valid(const call_request *event) {
    if (event->ticket.tool > CALL_TOOL_MAX || event->ticket.reserved != 0) return false;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return false;
    return event->args_bytes <= CALL_ARGS_MAX;
}

static bool submit_ask_address_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t expected_slot = ev_view_base(view) / EV_SCOPE_KINDS;
    if (system < 1U || system > CALL_SYSTEM_MAX || system != ev_view_system(view)) return false;
    return event->address.slot == expected_slot;
}

static bool submit_ask_authorize(submit_ask_run *run) {
    if (run->call->ticket.caller != CALL_CALLER_READER) return false;
    if (!submit_ask_worker_hash(run->call->ticket.person, run->worker_hash)) return false;
    return submit_ask_worker_allowed(run->book, run->worker_hash);
}

static bool submit_ask_open_args(submit_ask_work *work, const call_request *event, const ev_view *view,
                                 submit_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL || tail_bytes != event->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static void submit_ask_dispatch(submit_ask_run *run, submit_ask_work *work, const ev_view *view,
                                submit_ask_scratch *scratch) {
    if (run->now_utc < 0) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_TIME, true);
        return;
    }
    if (!submit_ask_open_args(work, run->call, view, scratch)) {
        submit_ask_refuse(run, SOURCES_SUBMIT_REASON_FIELD, true);
        return;
    }
    if (run->call->ticket.tool == SUBMIT_ASK_TOOL_SUBMIT) {
        submit_ask_handle_submit(run);
        return;
    }
    submit_ask_handle_known(run);
}

static bool submit_ask_setup_tool(uint16_t tool) {
    return tool >= SOURCES_SUBMIT_ASK_TOOLS && tool < SOURCES_SUBMIT_TOOLS;
}

void submit_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event,
                              ev_out *out) {
    uint32_t scratch_bytes = 0;
    submit_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    submit_ask_work work;
    submit_ask_run run = {.call = event, .book = submit_ask_read_book(view), .reader = &work.reader,
                          .out = out, .now_utc = head->time_us >= 0 ? head->time_us / 1000000 : -1};
    if (!submit_ask_ticket_valid(event) || !submit_ask_address_own(view, event)) return;
    if (submit_ask_setup_tool(event->ticket.tool)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch || run.book == NULL) {
        submit_ask_broken(event, out);
        return;
    }
    if (event->ticket.tool >= SUBMIT_ASK_TOOLS || !submit_ask_authorize(&run)) {
        submit_ask_refuse(&run, SOURCES_SUBMIT_REASON_CALLER, event->ticket.tool < SUBMIT_ASK_TOOLS);
        return;
    }
    submit_ask_dispatch(&run, &work, view, scratch);
}
