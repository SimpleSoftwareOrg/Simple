#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/money/ask_money/src/ask_money_glue.h"

typedef void (*ask_money_fn)(const ask_money_run *run);

typedef enum ask_money_caller { ASK_MONEY_OWNER_IN_PERSON, ASK_MONEY_ANYBODY, ASK_MONEY_OWNER_AT_COSTS } ask_money_caller;

static const ask_money_fn ask_money_tools[MONEY_TOOLS_OF_MONEY] = {ask_money_get, ask_money_list, ask_money_set};

static const ask_money_caller ask_money_callers[MONEY_TOOLS_OF_MONEY] = {ASK_MONEY_ANYBODY, ASK_MONEY_ANYBODY,
                                                                         ASK_MONEY_OWNER_IN_PERSON};

static bool ask_money_of_costs(uint16_t tool) {
    return tool >= MONEY_TOOL_ADD_COST_LINE && tool <= MONEY_TOOL_ANSWER_COST_GAP;
}

static bool ask_money_ours(uint16_t tool) {
    return tool < MONEY_TOOLS_OF_MONEY || tool == MONEY_TOOL_SET_NIGHT_INCOME || ask_money_of_costs(tool);
}

static void ask_money_start(const ask_money_run *run) {
    uint16_t tool = run->call->ticket.tool;
    if (tool == MONEY_TOOL_SET_NIGHT_INCOME) {
        ask_money_income(run);
    } else if (ask_money_of_costs(tool)) {
        ask_money_costs(run);
    } else {
        ask_money_tools[tool](run);
    }
}

static ask_money_caller ask_money_caller_of(uint16_t tool) {
    if (ask_money_of_costs(tool)) return ASK_MONEY_OWNER_AT_COSTS;
    return tool < MONEY_TOOLS_OF_MONEY ? ask_money_callers[tool] : ASK_MONEY_OWNER_IN_PERSON;
}

static const char ask_money_internal_failure[] = "the money data is not available.";
static const char ask_money_owners_only[] = "Refused: only an owner signed in as a person can change this.";
static const char ask_money_costs_only[] =
    "Refused: only owners signed in as a person can see or change costs; nothing was changed.";

typedef struct ask_money_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} ask_money_work;

void ask_money_answer(const money_answered_money *answered, core_str_t text, ev_out *out) {
    money_answered_money fixed = *answered;
    unsigned char *tail = NULL;
    if (core_narrow_u16(text.len, &fixed.text_bytes)) tail = ask_money_emit_money_answered_money(out, &fixed, fixed.text_bytes);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void ask_money_broken(const call_request *call, ev_out *out) {
    money_answered_money answered = {.call = *call, .outcome = MONEY_OUTCOME_BROKEN};
    ask_money_answer(&answered, core_str_from_cstr(ask_money_internal_failure), out);
}

void ask_money_refuse(const ask_money_run *run) {
    money_answered_money answered = {.call = *run->call, .outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    ask_money_answer(&answered, core_buf_str(run->reader->text), run->out);
}

bool ask_money_refused(const ask_money_run *run) {
    if (!args_failing(run->reader)) return false;
    ask_money_refuse(run);
    return true;
}

void ask_money_close(const ask_money_run *run, money_answered_money *answered) {
    if (ask_money_refused(run)) return;
    answered->call = *run->call;
    answered->outcome = MONEY_OUTCOME_READ;
    ask_money_answer(answered, (core_str_t){NULL, 0}, run->out);
}

bool ask_money_known(const ask_money_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_KEEP_CONTROL, .before = "unknown argument: ",
                      .after = "."};
    args_known(run->reader, &keys);
    return !args_failing(run->reader);
}

static bool ask_money_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool ask_money_envelope_holds(const call_request *call) {
    if (!ask_money_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool ask_money_for_cash(const call_request *call) {
    return call->ticket.tool >= MONEY_TOOLS_OF_MONEY && call->ticket.tool < MONEY_CASH_TOOLS_END;
}

static bool ask_money_allowed(const call_request *call, const money_venue_venue *venue) {
    if (ask_money_caller_of(call->ticket.tool) == ASK_MONEY_ANYBODY) return true;
    return call->ticket.caller == CALL_CALLER_PERSON && money_venue_person_owner(venue, call->ticket.person);
}

static void ask_money_turn_away(const call_request *call, ev_out *out) {
    bool costs = ask_money_caller_of(call->ticket.tool) == ASK_MONEY_OWNER_AT_COSTS;
    money_answered_money answered = {.call = *call, .outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    ask_money_answer(&answered, core_str_from_cstr(costs ? ask_money_costs_only : ask_money_owners_only), out);
}

static bool ask_money_open(ask_money_work *work, const call_request *call, const ev_view *view,
                           ask_money_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != call->args_bytes) return false;
    CORE_ARENA_START(&work->arena, scratch->arena);
    CORE_BUF_START(&work->text, scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

static bool ask_money_readable(const ask_money_run *run) {
    if (run->venue == NULL || run->book == NULL || run->sales == NULL) return false;
    return ask_money_ours(run->call->ticket.tool);
}

void ask_money_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    ask_money_scratch *scratch = ev_scratch(out, &scratch_bytes);
    ask_money_work work;
    ask_money_run run = {.call = event, .reader = &work.reader, .venue = ask_money_read_venue(view),
                         .book = ask_money_read_costs(view), .sales = ask_money_read_sales(view), .arena = &work.arena,
                         .time_us = head->time_us, .out = out};
    if (!ask_money_envelope_holds(event) || ask_money_for_cash(event)) return;
    if (!ask_money_readable(&run)) {
        ask_money_broken(event, out);
    } else if (!ask_money_allowed(event, run.venue)) {
        ask_money_turn_away(event, out);
    } else if (scratch == NULL || scratch_bytes < sizeof *scratch || !ask_money_open(&work, event, view, scratch)) {
        ask_money_broken(event, out);
    } else {
        ask_money_start(&run);
    }
}
