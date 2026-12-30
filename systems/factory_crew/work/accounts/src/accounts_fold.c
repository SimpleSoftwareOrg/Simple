#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "rt/conv.h"
#include "systems/factory_crew/work/accounts/src/accounts_glue.h"

void accounts_book_on_added(accounts_book *book, const ev_head *head, const crew_account_added *event, ev_bytes tail) {
    accounts_row *place = accounts_find(book, event->account) == NULL ? accounts_row_place(book) : NULL;
    accounts_row row = {.number = event->account, .person = event->person, .login = event->login,
                        .login_version = event->login_version, .goal_milli = event->goal_milli,
                        .reserve_milli = event->reserve_milli, .runs_at_once = event->runs_at_once,
                        .name_bytes = event->name_bytes, .vendor = event->vendor, .basis = event->basis,
                        .own_work = event->own_work, .name_seal = event->name_seal};
    (void)head;
    if (place == NULL || row.name_bytes > sizeof row.name || row.name_bytes != tail.len) return;
    memcpy(row.name, tail.bytes, row.name_bytes);
    *place = row;
}

static void close_row(accounts_book *book, accounts_row *row) {
    row->is_closed = 1;
    for (uint32_t index = 0; index < ACCOUNTS_LOANS; index++) {
        accounts_loan *loan = &book->loans[index];
        if (loan->account == row->number) memset(loan, 0, sizeof *loan);
    }
    for (uint32_t index = 0; index < ACCOUNTS_BINDINGS; index++) {
        accounts_binding *next = &book->bindings[index];
        if (next->account == row->number && next->goal == 0) memset(next, 0, sizeof *next);
    }
}

static void set_word(accounts_row *row, const crew_account_changed *event) {
    if (event->value > CREW_WORD_MORE) return;
    row->word = core_at_most_u8(event->value, CREW_WORD_MORE);
    row->word_until_us = event->until_us;
}

void accounts_book_on_changed(accounts_book *book, const ev_head *head, const crew_account_changed *event) {
    const accounts_row *known = accounts_find(book, event->account);
    accounts_row *row = known == NULL ? NULL : &book->rows[known - book->rows];
    uint16_t value = conv_low_u16(event->value);
    (void)head;
    if (row == NULL) return;
    if (event->what == CREW_CHANGED_GOAL) row->goal_milli = value;
    if (event->what == CREW_CHANGED_RESERVE) row->reserve_milli = value;
    if (event->what == CREW_CHANGED_RUNS) row->runs_at_once = value;
    if (event->what == CREW_CHANGED_WORD) set_word(row, event);
    if (event->what == CREW_CHANGED_CLOSED) close_row(book, row);
}

void accounts_book_on_lent(accounts_book *book, const ev_head *head, const crew_account_lent *event) {
    accounts_loan *place = accounts_loan_place(book, event);
    const accounts_row *row = accounts_find(book, event->account);
    accounts_loan loan = {.account = event->account, .person = event->person, .goal = event->goal,
                          .until_us = event->until_us};
    (void)head;
    if (place == NULL || row == NULL || row->is_closed != 0) return;
    if (event->state != CREW_LENT) memset(&loan, 0, sizeof loan);
    *place = loan;
}

static int64_t used_at(const ev_head *head) {
    return ev_time_known(head) ? head->time_us : INT64_MAX;
}

void accounts_book_on_bound(accounts_book *book, const ev_head *head, const crew_account_bound *event) {
    accounts_wish wish = {.goal = event->goal, .person = event->person, .vendor = event->vendor};
    accounts_binding *place = accounts_binding_place(book, &wish, head->time_us);
    if (place == NULL) return;
    *place = (accounts_binding){.account = event->account, .goal = event->goal, .person = event->person,
                                .used_us = used_at(head), .vendor = event->vendor};
}

void accounts_book_on_ruled(accounts_book *book, const ev_head *head, const crew_vendor_rule *event) {
    crew_vendor_rule *place = accounts_rule_place(book, event->vendor);
    (void)head;
    if (place != NULL) *place = *event;
}

static void see_goal(accounts_book *book, uint64_t number) {
    uint64_t *lowest = &book->goals[0];
    if (accounts_knows_goal(book, number)) return;
    for (uint32_t index = 1; index < ACCOUNTS_GOALS; index++) {
        if (book->goals[index] < *lowest) lowest = &book->goals[index];
    }
    book->goals_known_up_to = number < *lowest ? number : *lowest;
    if (number > *lowest) *lowest = number;
}

void accounts_book_on_seat_asked(accounts_book *book, const ev_head *head, const crew_seat_asked *event) {
    if (event->job == CREW_JOB_ANSWERER) return;
    for (uint32_t index = 0; index < ACCOUNTS_BINDINGS; index++) {
        accounts_binding *row = &book->bindings[index];
        if (row->account == 0 || row->person != event->person) continue;
        if (accounts_next_goes(book, row, event)) memset(row, 0, sizeof *row);
        if (row->goal == event->goal) row->used_us = used_at(head);
    }
    see_goal(book, event->goal);
}

void accounts_book_on_tick(accounts_book *book, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void accounts_book_on_wake(accounts_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

void accounts_book_on_started(accounts_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}
