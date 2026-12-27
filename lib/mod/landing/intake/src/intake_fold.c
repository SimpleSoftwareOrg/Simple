#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/intake/src/intake_part.h"

static intake_change *place_for(intake_book *book, uint32_t change) {
    intake_change *empty = NULL;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        if (book->changes[index].offer.change == change) return &book->changes[index];
        if (empty == NULL && book->changes[index].offer.change == 0) empty = &book->changes[index];
    }
    return empty;
}

void intake_book_on_offered(intake_book *book, const ev_head *head, const landing_offered *event) {
    (void)head;
    if (book->newest_change < event->change) book->newest_change = event->change;
    (void)intake_project_row(book, event->project);
    intake_change *row = place_for(book, event->change);
    if (row == NULL) return;
    memset(row, 0, sizeof *row);
    row->offer = (intake_offer){.item = event->item, .author = {.run = event->run, .person = event->person}, .word = event->word,
                                .change = event->change, .version = event->version,
                                .project = event->project, .word_kind = event->word_kind, .id_bytes = event->id_bytes};
    memcpy(row->offer.commit, event->commit, sizeof row->offer.commit);
}

void intake_book_on_agreed(intake_book *book, const ev_head *head, const landing_agreed *event) {
    book->heard = intake_word_of(head, event);
}

void intake_book_on_not_agreed(intake_book *book, const ev_head *head, const landing_not_agreed *event) {
    bool stopped = event->why == LANDING_SAYS_NO_STOPPED;
    book->heard = (intake_word){.who = {.run = event->run, .person = event->person}, .seq = head->seq, .change = event->change,
                                .version = event->version, .goes = stopped ? LANDING_LEFT_STOPPED : LANDING_LEFT_READER_NO};
}

void intake_book_on_wished(intake_book *book, const ev_head *head, const landing_wished *event) {
    book->heard = (intake_word){.who = {.person = event->person}, .seq = head->seq, .change = event->change,
                                .version = event->version, .goes = event->what == LANDING_WISH_OUT ? LANDING_LEFT_WITHDRAWN : 0};
}

void intake_book_on_answered(intake_book *book, const ev_head *head, const landing_answered *event) {
    (void)head;
    intake_yes yes;
    intake_word word = book->heard;
    book->heard = (intake_word){0};
    bool taken = event->result == LANDING_RESULT_TAKEN || event->result == LANDING_RESULT_TAKEN_FOR_LATER;
    if (!taken || word.seq == 0 || word.seq != event->about) return;
    intake_change *row = intake_row(book, word.change, word.version);
    if (row == NULL) return;
    if (word.goes != 0) row->goes = (intake_goes){.person = word.who.person, .why = word.goes};
    else if (word.agrees != 0 && intake_take_yes(book, row, &word, &yes)) row->yes = yes;
}

void intake_book_on_joined(intake_book *book, const ev_head *head, const landing_joined *event) {
    (void)head;
    if (book->newest_seat < event->seat) book->newest_seat = event->seat;
    intake_change *row = intake_row(book, event->change, event->version);
    if (row == NULL) return;
    row->seat = event->seat;
    row->seat_class = event->class;
    row->alone = event->alone;
}

void intake_book_on_held(intake_book *book, const ev_head *head, const landing_held *event) {
    (void)head;
    intake_change *row = intake_row(book, event->change, event->version);
    if (row != NULL) row->held_why = event->why;
}

void intake_book_on_left(intake_book *book, const ev_head *head, const landing_left *event) {
    intake_change *row = intake_row(book, event->change, event->version);
    if (row == NULL) return;
    intake_remember(book, row, INTAKE_WENT_BACK, head->seq);
    memset(row, 0, sizeof *row);
}

void intake_book_on_fit_wanted(intake_book *book, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail) {
    landing_fit_row one;
    if (event->what != LANDING_FIT_TREES || event->changes != 1 || tail.len < sizeof one) return;
    memcpy(&one, tail.bytes, sizeof one);
    intake_change *row = intake_row(book, one.change, one.version);
    if (row == NULL) return;
    row->trial.wanted = head->seq;
    row->trial.wanted_on = event->on_landing;
    row->trial.again_s = clockwake_end(head->time_us, INTAKE_TRIAL_MOST_S);
}

static bool says_something(uint8_t result) {
    return result == LANDING_FITTED_FITS || result == LANDING_FITTED_NOT_LATEST || result == LANDING_FITTED_MAKE_AGAIN ||
           result == LANDING_FITTED_NOT_HERE;
}

void intake_book_on_fitted(intake_book *book, const ev_head *head, const landing_fitted *event) {
    intake_change *row = intake_row(book, event->change, event->version);
    if (row == NULL || row->trial.wanted == 0 || row->trial.wanted != event->wanted) return;
    row->trial.wanted = 0;
    row->trial.again_s = 0;
    if (event->on_landing != intake_landing_of(book, row)) return;
    if (says_something(event->result)) {
        row->trial = (intake_trial){.tried_on = event->on_landing, .result = event->result,
                                    .protected = event->protected};
        return;
    }
    if (row->trial.failures < UINT8_MAX) row->trial.failures++;
    row->trial.again_s = clockwake_end(head->time_us, intake_wait_s(row->trial.failures));
}

void intake_book_on_clock_tick(intake_book *book, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void intake_book_on_clock_wake(intake_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

void intake_book_on_started(intake_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}
