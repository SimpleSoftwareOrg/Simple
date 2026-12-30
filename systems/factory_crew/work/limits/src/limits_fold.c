#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "rt/conv.h"
#include "systems/factory_crew/work/limits/src/limits_glue.h"

static limits_account *place_of(limits_book *book, uint64_t number) {
    const limits_account *known = limits_find(book, number);
    return known == NULL ? NULL : &book->accounts[known - book->accounts];
}

static limits_account *new_place(limits_book *book) {
    limits_account *oldest = NULL;
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS; index++) {
        limits_account *account = &book->accounts[index];
        if (account->number == 0) return account;
        if (account->is_closed != 0 && (oldest == NULL || account->number < oldest->number)) oldest = account;
    }
    return oldest;
}

void limits_book_on_added(limits_book *book, const ev_head *head, const crew_account_added *event) {
    limits_account *place = limits_find(book, event->account) == NULL ? new_place(book) : NULL;
    (void)head;
    if (place == NULL) return;
    memset(place, 0, sizeof *place);
    place->number = event->account;
    place->owner = event->person;
    place->goal_milli = event->goal_milli;
    place->vendor = event->vendor;
}

void limits_book_on_changed(limits_book *book, const ev_head *head, const crew_account_changed *event) {
    limits_account *account = place_of(book, event->account);
    (void)head;
    if (account == NULL) return;
    if (event->what == CREW_CHANGED_GOAL) account->goal_milli = conv_low_u16(event->value);
    if (event->what == CREW_CHANGED_WORD) {
        account->word = conv_low_u8(event->value);
        account->word_until_us = event->until_us;
    }
    if (event->what == CREW_CHANGED_CLOSED) {
        account->is_closed = 1;
        memset(&account->held, 0, sizeof account->held);
        memset(account->rows, 0, sizeof account->rows);
    }
}

uint32_t limits_place(const limits_account *account, uint8_t window, uint8_t group) {
    const limits_row *known = limits_row_of(account, window, group);
    if (known != NULL) return core_at_most_u8((uint64_t)(known - account->rows), LIMITS_ROWS - 1u);
    for (uint32_t index = 0; index < LIMITS_ROWS; index++) {
        if (account->rows[index].seen.account == 0) return index;
    }
    return LIMITS_ROWS;
}

static void follow(const limits_account *account, limits_row *row, int64_t now_us) {
    paceline_rule rule = limits_rule(account);
    paceline_reading reading = limits_reading(row);
    paceline_note(&rule, &row->line, &reading, now_us);
}

static void forget_word(limits_account *account, int64_t now_us) {
    if (!limits_is_empty(account, now_us)) account->held.said_empty = 0;
}

void limits_book_on_seen(limits_book *book, const ev_head *head, const crew_limit_seen *event) {
    limits_account *account = place_of(book, event->account);
    uint32_t place = account == NULL ? LIMITS_ROWS : limits_place(account, event->window, event->limit_group);
    limits_row *row;
    if (place == LIMITS_ROWS || account->is_closed != 0) return;
    forget_word(account, head->time_us);
    row = &account->rows[place];
    row->seen = *event;
    if (event->source == CREW_FROM_REFUSAL) {
        row->refused_us = event->read_us;
        row->refused_until_us = event->resets_us;
    }
    follow(account, row, head->time_us);
    forget_word(account, head->time_us);
}

void limits_book_on_pace(limits_book *book, const ev_head *head, const crew_pace_changed *event) {
    limits_account *account = place_of(book, event->account);
    uint32_t place = account == NULL ? LIMITS_ROWS : limits_place(account, event->window, event->limit_group);
    (void)head;
    if (place == LIMITS_ROWS || account->rows[place].seen.account == 0) return;
    account->rows[place].pace = event->state;
    account->rows[place].since_us = event->since_us;
}

void limits_book_on_held(limits_book *book, const ev_head *head, const crew_reset_held *event) {
    limits_account *account = place_of(book, event->account);
    limits_held *held = account == NULL ? NULL : &account->held;
    if (held == NULL || account->is_closed != 0) return;
    if (held->count != event->count || held->until_us != event->valid_until_us) {
        *held = (limits_held){.until_us = event->valid_until_us, .count = event->count};
        return;
    }
    if (limits_held_ends(held, head->time_us)) held->said_end = 1;
    if (limits_is_empty(account, head->time_us)) held->said_empty = 1;
}

void limits_book_on_wanted(limits_book *book, const ev_head *head, const proc_start_wanted *event) {
    if (book->run.number != 0 && book->run.has_table == 0) book->lost_tables++;
    book->run = (limits_run){.number = event->run_id, .asked_us = head->time_us};
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS * LIMITS_ROWS; index++) {
        limits_account *account = &book->accounts[index / LIMITS_ROWS];
        limits_row *row = &account->rows[index % LIMITS_ROWS];
        if (row->seen.account != 0) follow(account, row, head->time_us);
    }
}

void limits_book_on_stored(limits_book *book, const ev_head *head, const proc_output_stored *event) {
    (void)head;
    if (event->run_id == book->run.number && event->stream == PROC_STREAM_STDOUT) book->run.has_table = 1;
}

void limits_book_on_killed(limits_book *book, const ev_head *head, const proc_kill_wanted *event) {
    (void)head;
    if (event->run_id == book->run.number) book->lost_tables++;
}

void limits_book_on_tick(limits_book *book, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void limits_book_on_wake(limits_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

void limits_book_on_started(limits_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    book->starts = event->starts;
    book->wake_s = 0;
}
