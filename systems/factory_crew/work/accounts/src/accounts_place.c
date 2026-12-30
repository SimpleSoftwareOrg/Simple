#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/units.h"
#include "systems/factory_crew/work/accounts/src/accounts_glue.h"

static const int64_t quiet_us = (int64_t)ACCOUNTS_QUIET_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

accounts_row *accounts_row_place(accounts_book *book) {
    accounts_row *oldest = NULL;
    for (uint32_t index = 0; index < ACCOUNTS_MOST; index++) {
        accounts_row *row = &book->rows[index];
        if (row->number == 0) return row;
        if (row->is_closed != 0 && (oldest == NULL || row->number < oldest->number)) oldest = row;
    }
    return oldest;
}

const accounts_loan *accounts_find_loan(const accounts_book *book, const crew_account_lent *lent) {
    for (uint32_t index = 0; index < ACCOUNTS_LOANS; index++) {
        const accounts_loan *loan = &book->loans[index];
        if (loan->account != lent->account || loan->account == 0) continue;
        if (loan->person == lent->person && loan->goal == lent->goal) return loan;
    }
    return NULL;
}

accounts_loan *accounts_loan_place(accounts_book *book, const crew_account_lent *lent) {
    const accounts_loan *known = accounts_find_loan(book, lent);
    if (known != NULL) return &book->loans[known - book->loans];
    for (uint32_t index = 0; index < ACCOUNTS_LOANS; index++) {
        if (book->loans[index].account == 0) return &book->loans[index];
    }
    return NULL;
}

static bool is_quiet(const accounts_binding *row, int64_t now_us) {
    return row->goal != 0 && now_us > quiet_us && row->used_us < now_us - quiet_us;
}

accounts_binding *accounts_binding_place(accounts_book *book, const accounts_wish *wish, int64_t now_us) {
    const accounts_binding *known = accounts_bound(book, wish);
    accounts_binding *quietest = NULL;
    if (known != NULL) return &book->bindings[known - book->bindings];
    for (uint32_t index = 0; index < ACCOUNTS_BINDINGS; index++) {
        accounts_binding *row = &book->bindings[index];
        if (row->account == 0) return row;
        if (is_quiet(row, now_us) && (quietest == NULL || row->used_us < quietest->used_us)) quietest = row;
    }
    return quietest;
}

crew_vendor_rule *accounts_rule_place(accounts_book *book, uint8_t vendor) {
    const crew_vendor_rule *known = accounts_rule(book, vendor);
    if (known != NULL) return &book->rules[known - book->rules];
    for (uint32_t index = 0; index < ACCOUNTS_VENDORS; index++) {
        if (book->rules[index].vendor == 0) return &book->rules[index];
    }
    return NULL;
}

static const accounts_row *oldest_open(const accounts_book *book, const accounts_wish *wish) {
    const accounts_row *oldest = NULL;
    for (uint32_t index = 0; index < ACCOUNTS_MOST; index++) {
        const accounts_row *row = &book->rows[index];
        if (row->number == 0 || row->is_closed != 0) continue;
        if (row->person != wish->person || row->vendor != wish->vendor) continue;
        if (oldest == NULL || row->number < oldest->number) oldest = row;
    }
    return oldest;
}

bool accounts_rule_allows(const accounts_book *book, uint64_t goal, const accounts_row *row) {
    accounts_wish wish = {.goal = goal, .person = row->person, .vendor = row->vendor};
    const crew_vendor_rule *rule = accounts_rule(book, row->vendor);
    const accounts_binding *bound = goal == 0 ? NULL : accounts_bound(book, &wish);
    const accounts_row *held = bound == NULL ? oldest_open(book, &wish) : accounts_find(book, bound->account);
    if (rule == NULL || rule->account_change != CREW_CHANGE_NEVER) return true;
    return held == NULL || held->is_closed != 0 || held->number == row->number;
}

bool accounts_knows_goal(const accounts_book *book, uint64_t number) {
    if (number <= book->goals_known_up_to) return true;
    for (uint32_t index = 0; index < ACCOUNTS_GOALS; index++) {
        if (book->goals[index] == number) return true;
    }
    return false;
}

bool accounts_next_goes(const accounts_book *book, const accounts_binding *next, const crew_seat_asked *seat) {
    accounts_wish wish = {.goal = seat->goal, .person = next->person, .vendor = next->vendor};
    const accounts_row *row = accounts_find(book, next->account);
    if (row == NULL || next->goal != 0 || next->person != seat->person) return false;
    if (seat->job == CREW_JOB_ANSWERER || seat->own_work != 0 || accounts_knows_goal(book, seat->goal)) return false;
    return accounts_bound(book, &wish) == NULL && accounts_rule_allows(book, seat->goal, row);
}
