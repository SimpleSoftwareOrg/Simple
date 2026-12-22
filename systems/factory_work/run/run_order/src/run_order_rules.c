#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_order/run_order.h"

static bool starts(uint8_t verb) {
    return verb == RUN_VERB_START || verb == RUN_VERB_RETRY;
}

static bool limits_fit(const run_order_choice *choice) {
    if (choice->wall_limit_ms == 0u || choice->wall_limit_ms > RUN_ASKED_WALL_MAX_MS) return false;
    return choice->steps > 0u && choice->steps <= RUN_STEPS_MAX;
}

static void take_limits(run_order_choice *choice, const run_order_ask *ask) {
    bool has_wall = (ask->given & RUN_GIVEN_WALL) != 0u;
    bool has_steps = (ask->given & RUN_GIVEN_STEPS) != 0u;
    choice->wall_limit_ms = has_wall ? ask->wall_limit_ms : (uint32_t)RUN_ASKED_WALL_DEFAULT_MS;
    choice->steps = has_steps ? ask->steps : (uint16_t)RUN_STEPS_DEFAULT;
}

run_order_ask run_order_of_asked(const run_asked *asked) {
    uint8_t given = asked->wall_limit_ms > 0u ? RUN_GIVEN_WALL : 0;
    return (run_order_ask){.call_seq = asked->call_seq, .run_id = asked->run_id, .issue = asked->issue,
                           .wall_limit_ms = asked->wall_limit_ms, .given = given, .verb = asked->verb, .source = asked->source};
}

run_order_ask run_order_of_start(const run_start_asked *asked) {
    return (run_order_ask){.call_seq = asked->call_seq, .issue = asked->issue, .wall_limit_ms = asked->wall_limit_ms,
                           .steps = asked->steps, .given = asked->given, .verb = RUN_VERB_START, .source = asked->source};
}

static void choose_new(run_order_choice *choice, const run_ledger_book *book, uint64_t new_id) {
    const run_ledger_row *live = run_ledger_live(book);
    choice->run_id = 0;
    if (choice->issue == 0u || choice->issue > RUN_ORDER_ISSUE_MAX) choice->answer = RUN_ANSWER_BAD_ISSUE;
    else if (!limits_fit(choice)) choice->answer = RUN_ANSWER_BAD_LIMIT;
    else if (live != NULL) choice->answer = RUN_ANSWER_BUSY;
    if (live != NULL && choice->answer == RUN_ANSWER_BUSY) choice->run_id = live->run_id;
    if (choice->answer == RUN_ANSWER_TAKEN) choice->run_id = new_id;
}

static void keep_limits(run_order_choice *choice, const run_ledger_row *row) {
    if (row->wall_limit_ms > 0u) choice->wall_limit_ms = row->wall_limit_ms;
    if (row->step_limit > 0u) choice->steps = row->step_limit;
}

static const run_ledger_row *row_of(const run_ledger_book *book, const run_order_ask *asked) {
    if (asked->run_id == 0u && asked->source != RUN_SOURCE_SCREEN) return run_ledger_newest(book);
    return asked->run_id == 0u ? NULL : run_ledger_find(book, asked->run_id);
}

static void choose_row(run_order_choice *choice, const run_ledger_book *book, const run_order_ask *asked) {
    const run_ledger_row *row = row_of(book, asked);
    choice->row = row;
    choice->run_id = asked->run_id;
    if (row == NULL) {
        choice->answer = RUN_ANSWER_UNKNOWN_RUN;
        return;
    }
    choice->run_id = row->run_id;
    choice->issue = row->issue;
    if (!run_ledger_can(row, asked->verb)) choice->answer = RUN_ANSWER_WRONG_STATE;
    if (asked->verb == RUN_VERB_RETRY) keep_limits(choice, row);
}

bool run_order_over(const run_ledger_row *row, uint32_t steps) {
    if (row == NULL || row->phase != RUN_PHASE_RUNNING || row->halt != RUN_HALT_NONE) return false;
    return row->step_limit > 0u && steps >= row->step_limit;
}

bool run_order_frees(const run_ledger_row *row, const run_pull_seen *event) {
    if (row == NULL || event->state != RUN_PULL_MERGED || event->pull == 0u) return false;
    if (row->run_id != event->run_id || row->pull != event->pull || row->pull_state == RUN_PULL_MERGED) return false;
    return run_ledger_can(row, RUN_VERB_DISCARD);
}

run_order_choice run_order_choose(const run_ledger_book *book, const run_order_ask *ask, uint64_t new_id) {
    run_order_choice choice = {.issue = ask->issue, .answer = RUN_ANSWER_TAKEN};
    take_limits(&choice, ask);
    if (ask->verb == RUN_VERB_ISSUES) return choice;
    if (ask->verb != RUN_VERB_START) choose_row(&choice, book, ask);
    if (choice.answer == RUN_ANSWER_TAKEN && starts(ask->verb)) choose_new(&choice, book, new_id);
    return choice;
}
