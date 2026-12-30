#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_order/run_order.h"

static bool starts(uint8_t verb) {
    return verb == RUN_VERB_START || verb == RUN_VERB_RETRY;
}

static const run_ledger_row *in_the_way(const run_ledger_book *book, uint32_t project, uint32_t issue) {
    const run_ledger_row *same = run_ledger_working_on(book, project, issue);
    if (same != NULL) return same;
    if (run_ledger_working(book) < run_ledger_limit(book)) return NULL;
    return run_ledger_working_newest(book);
}

static bool limits_fit(const run_order_choice *choice) {
    if (choice->wall_limit_ms == 0u || choice->wall_limit_ms > RUN_ASKED_WALL_MAX_MS) return false;
    return choice->steps > 0u && choice->steps <= RUN_STEPS_MAX;
}

static void take_limits(run_order_choice *choice, const run_order_ask *ask) {
    choice->wall_limit_ms = RUN_ASKED_WALL_DEFAULT_MS;
    choice->steps = RUN_STEPS_DEFAULT;
    if ((ask->given & RUN_GIVEN_WALL) != 0u) choice->wall_limit_ms = ask->wall_limit_ms;
    if ((ask->given & RUN_GIVEN_STEPS) != 0u) choice->steps = ask->steps;
}

run_order_ask run_order_of_asked(const run_asked *asked) {
    uint8_t given = asked->wall_limit_ms > 0u ? RUN_GIVEN_WALL : 0;
    return (run_order_ask){.call_seq = asked->call_seq, .run_id = asked->run_id, .issue = asked->issue,
                           .project = RUN_PROJECT_FIRST, .wall_limit_ms = asked->wall_limit_ms, .given = given, .verb = asked->verb, .source = asked->source};
}

run_order_ask run_order_of_start(const run_start_asked *asked) {
    return (run_order_ask){.call_seq = asked->call_seq, .issue = asked->issue, .wall_limit_ms = asked->wall_limit_ms,
                           .project = RUN_PROJECT_FIRST, .steps = asked->steps, .given = asked->given, .verb = RUN_VERB_START,
                           .source = asked->source};
}

run_order_ask run_order_of_project(const run_project_asked *asked) {
    return (run_order_ask){.named = asked, .call_seq = asked->call_seq, .project = asked->project, .issue = asked->issue,
                           .wall_limit_ms = asked->wall_limit_ms, .steps = asked->steps, .given = asked->given,
                           .verb = RUN_VERB_START, .source = asked->source};
}

static bool is_offered(const run_order_ask *ask) {
    return ask->named == NULL || (ask->named->role == RUN_ROLE_BUILDING && ask->named->program == RUN_PROGRAM_OF_SETTINGS);
}

static uint8_t free_place(const run_ledger_book *book) {
    uint8_t place = RUN_PLACE_FIRST;
    while (place < RUN_PLACE_LAST && run_ledger_holds_place(book, place)) place++;
    return place;
}

static void choose_new(run_order_choice *choice, const run_ledger_book *book, uint64_t new_id) {
    const run_ledger_row *other = in_the_way(book, choice->project, choice->issue);
    choice->run_id = 0;
    if (choice->issue == 0u || choice->issue > RUN_ORDER_ISSUE_MAX) choice->answer = RUN_ANSWER_BAD_ISSUE;
    else if (!limits_fit(choice)) choice->answer = RUN_ANSWER_BAD_LIMIT;
    else if (other != NULL) choice->answer = RUN_ANSWER_BUSY;
    if (other != NULL && choice->answer == RUN_ANSWER_BUSY) choice->run_id = other->run_id;
    if (choice->answer != RUN_ANSWER_TAKEN) return;
    choice->run_id = new_id;
    choice->place = free_place(book);
}

static void keep_limits(run_order_choice *choice, const run_ledger_row *row) {
    if (row->wall_limit_ms > 0u) choice->wall_limit_ms = row->wall_limit_ms;
    if (row->step_limit > 0u) choice->steps = row->step_limit;
}

static const run_ledger_row *row_of(const run_ledger_book *book, const run_order_ask *asked) {
    if (asked->run_id != 0u) return run_ledger_find(book, asked->run_id);
    if (asked->source == RUN_SOURCE_SCREEN || run_ledger_working(book) > 1u) return NULL;
    return run_ledger_newest(book);
}

static void check_publish_busy(run_order_choice *choice, const run_ledger_book *book, const run_ledger_row *row) {
    const run_ledger_row *follower = run_ledger_working_after(book, row->run_id);
    if (follower == NULL) follower = run_ledger_publishing_after(book, row->run_id);
    if (follower == NULL) return;
    choice->answer = RUN_ANSWER_BUSY;
    choice->run_id = follower->run_id;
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
    choice->project = run_ledger_project(row);
    bool published = asked->verb == RUN_VERB_PUBLISH && run_ledger_published_after(book, row->run_id) != NULL;
    if (!run_ledger_can(row, asked->verb) || published) choice->answer = RUN_ANSWER_WRONG_STATE;
    else if (asked->verb == RUN_VERB_PUBLISH) check_publish_busy(choice, book, row);
    if (asked->verb == RUN_VERB_RETRY) keep_limits(choice, row);
}

static bool same_patch(const run_ledger_row *row, const unsigned char *patch) {
    return memcmp(row->patch, patch, sizeof row->patch) == 0;
}

static void check_again_busy(run_order_choice *choice, const run_ledger_book *book, const run_ledger_row *row) {
    const run_ledger_row *other = in_the_way(book, run_ledger_project(row), row->issue);
    if (other == NULL) return;
    choice->answer = RUN_ANSWER_BUSY;
    choice->run_id = other->run_id;
}

static void check_again_row(run_order_choice *choice, const run_ledger_book *book, const run_again_asked *asked) {
    const run_ledger_row *row = choice->row;
    choice->issue = row->issue;
    choice->project = run_ledger_project(row);
    keep_limits(choice, row);
    if (!run_ledger_may_follow(row) || !same_patch(row, asked->patch)) choice->answer = RUN_ANSWER_WRONG_STATE;
    else if (row->tries >= RUN_TRIES_MAX) choice->answer = RUN_ANSWER_TRIES;
    else check_again_busy(choice, book, row);
}

run_order_choice run_order_choose_again(const run_ledger_book *book, const run_again_asked *asked, uint64_t new_id) {
    run_order_choice choice = {.run_id = asked->run_id, .wall_limit_ms = RUN_ASKED_WALL_DEFAULT_MS,
                               .steps = RUN_STEPS_DEFAULT, .answer = RUN_ANSWER_TAKEN};
    choice.row = asked->run_id == 0u ? NULL : run_ledger_find(book, asked->run_id);
    if (choice.row == NULL) choice.answer = RUN_ANSWER_UNKNOWN_RUN;
    else check_again_row(&choice, book, asked);
    if (choice.answer != RUN_ANSWER_TAKEN) return choice;
    choice.run_id = new_id;
    choice.place = free_place(book);
    return choice;
}

bool run_order_over(const run_ledger_row *row, uint32_t steps) {
    if (row == NULL || row->phase != RUN_PHASE_RUNNING || row->halt != RUN_HALT_NONE) return false;
    return row->step_limit > 0u && steps > row->step_limit;
}

bool run_order_frees(const run_ledger_row *row, const run_pull_seen *event) {
    if (row == NULL || event->state != RUN_PULL_MERGED || event->pull == 0u) return false;
    if (row->run_id != event->run_id || row->pull != event->pull || row->pull_state == RUN_PULL_MERGED) return false;
    return run_ledger_can(row, RUN_VERB_DISCARD);
}

run_order_choice run_order_choose(const run_ledger_book *book, const run_order_ask *ask, uint64_t new_id) {
    run_order_choice choice = {.project = ask->project == 0u ? RUN_PROJECT_FIRST : ask->project, .issue = ask->issue, .answer = RUN_ANSWER_TAKEN};
    take_limits(&choice, ask);
    if (ask->verb == RUN_VERB_ISSUES) return choice;
    if (!is_offered(ask)) choice.answer = RUN_ANSWER_REFUSED;
    if (ask->verb != RUN_VERB_START) choose_row(&choice, book, ask);
    if (choice.answer == RUN_ANSWER_TAKEN && starts(ask->verb)) choose_new(&choice, book, new_id);
    return choice;
}
