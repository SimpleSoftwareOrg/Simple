#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_order/run_order.h"

static bool starts(uint8_t verb) {
    return verb == RUN_VERB_START || verb == RUN_VERB_RETRY;
}

static void choose_new(run_order_choice *choice, const run_ledger_book *book, uint64_t new_id) {
    const run_ledger_row *live = run_ledger_live(book);
    choice->run_id = 0;
    if (choice->issue == 0u || choice->issue > RUN_ORDER_ISSUE_MAX) choice->answer = RUN_ANSWER_BAD_ISSUE;
    else if (choice->wall_limit_ms > RUN_ASKED_WALL_MAX_MS) choice->answer = RUN_ANSWER_REFUSED;
    else if (live != NULL) choice->answer = RUN_ANSWER_BUSY;
    if (live != NULL && choice->answer == RUN_ANSWER_BUSY) choice->run_id = live->run_id;
    if (choice->answer == RUN_ANSWER_TAKEN) choice->run_id = new_id;
}

static const run_ledger_row *row_of(const run_ledger_book *book, const run_asked *asked) {
    if (asked->run_id == 0u && asked->source != RUN_SOURCE_SCREEN) return run_ledger_newest(book);
    return asked->run_id == 0u ? NULL : run_ledger_find(book, asked->run_id);
}

static void choose_row(run_order_choice *choice, const run_ledger_book *book, const run_asked *asked) {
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
}

bool run_order_frees(const run_ledger_row *row, const run_pull_seen *event) {
    if (row == NULL || event->state != RUN_PULL_MERGED || event->pull == 0u) return false;
    if (row->run_id != event->run_id || row->pull != event->pull || row->pull_state == RUN_PULL_MERGED) return false;
    return run_ledger_can(row, RUN_VERB_DISCARD);
}

run_order_choice run_order_choose(const run_ledger_book *book, const run_asked *asked, uint64_t new_id) {
    run_order_choice choice = {.issue = asked->issue, .wall_limit_ms = asked->wall_limit_ms, .answer = RUN_ANSWER_TAKEN};
    if (choice.wall_limit_ms == 0u) choice.wall_limit_ms = RUN_ASKED_WALL_DEFAULT_MS;
    if (asked->verb == RUN_VERB_ISSUES) return choice;
    if (asked->verb != RUN_VERB_START) choose_row(&choice, book, asked);
    if (choice.answer == RUN_ANSWER_TAKEN && starts(asked->verb)) choose_new(&choice, book, new_id);
    return choice;
}
