#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/hands/src/hands_part.h"

static hands_change *place_for_change(hands_book *book, uint32_t change) {
    hands_change *same = hands_change_row(book, change);
    hands_change *oldest = &book->changes[0];
    if (same != NULL) return same;
    for (uint32_t index = 0; index < HANDS_CHANGES; index++) {
        if (book->changes[index].change < oldest->change) oldest = &book->changes[index];
    }
    return oldest;
}

void hands_book_on_offered(hands_book *book, const ev_head *head, const landing_offered *event) {
    (void)head;
    hands_change *row = place_for_change(book, event->change);
    memset(row, 0, sizeof *row);
    row->change = event->change;
    row->version = event->version;
    row->project = event->project;
    row->id_bytes = event->id_bytes;
    memcpy(row->commit, event->commit, sizeof row->commit);
}

enum { WORTH_OF_READ = 1, WORTH_OF_PROTECTED };

static uint32_t worth_of(const hands_yes *yes) {
    if (yes->seq == 0) return 0;
    return yes->kind == LANDING_AGREES_READ ? WORTH_OF_READ : WORTH_OF_PROTECTED;
}

static bool is_less(const hands_yes *one, const hands_yes *other) {
    if (worth_of(one) != worth_of(other)) return worth_of(one) < worth_of(other);
    return one->seq < other->seq;
}

static bool same_giver(const hands_yes *one, const hands_yes *other) {
    return one->kind == other->kind && one->person == other->person && memcmp(&one->run, &other->run, sizeof one->run) == 0;
}

static void take(hands_change *row, const hands_yes *yes) {
    hands_yes *place = &row->yeses[0];
    for (uint32_t index = 1; index < HANDS_YESES; index++) {
        if (is_less(&row->yeses[index], place)) place = &row->yeses[index];
    }
    for (uint32_t index = 0; index < HANDS_YESES; index++) {
        if (same_giver(&row->yeses[index], yes)) place = &row->yeses[index];
    }
    *place = *yes;
}

void hands_book_on_agreed(hands_book *book, const ev_head *head, const landing_agreed *event) {
    hands_change *row = hands_change_row(book, event->change);
    bool counts = event->kind == LANDING_AGREES_READ || event->kind == LANDING_AGREES_PROTECTED;
    if (!counts || row == NULL || row->version != event->version) return;
    if (memcmp(row->commit, event->commit, sizeof row->commit) != 0) return;
    hands_yes *oldest = &row->waiting[0];
    for (uint32_t index = 1; index < HANDS_WAITING_YESES; index++) {
        if (row->waiting[index].seq < oldest->seq) oldest = &row->waiting[index];
    }
    *oldest = (hands_yes){.run = event->run, .settled = event->settled, .seq = head->seq, .person = event->person,
                          .kind = event->kind, .class = event->class};
}

static void hear(hands_change *row, const landing_answered *event) {
    for (uint32_t index = 0; index < HANDS_WAITING_YESES; index++) {
        hands_yes *yes = &row->waiting[index];
        if (yes->seq != event->about) continue;
        if (event->result == LANDING_RESULT_TAKEN) take(row, yes);
        memset(yes, 0, sizeof *yes);
    }
}

void hands_book_on_answered(hands_book *book, const ev_head *head, const landing_answered *event) {
    (void)head;
    hands_change *row = hands_change_row(book, event->change);
    if (row != NULL && event->about != 0) hear(row, event);
}

void hands_book_on_left(hands_book *book, const ev_head *head, const landing_left *event) {
    (void)head;
    hands_change *row = hands_change_row(book, event->change);
    if (row != NULL && row->version == event->version) memset(row, 0, sizeof *row);
}

static uint32_t questions_of(const hands_book *book, uint32_t project) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < HANDS_QUESTIONS; index++) {
        if (book->questions[index].project == project) count++;
    }
    return count;
}

static hands_question *place_for_question(hands_book *book) {
    hands_question *place = NULL;
    uint32_t most = 0;
    for (uint32_t index = 0; index < HANDS_QUESTIONS; index++) {
        hands_question *row = &book->questions[index];
        if (row->build == 0) return row;
        uint32_t count = questions_of(book, row->project);
        if (count < most || (count == most && row->build > place->build)) continue;
        place = row;
        most = count;
    }
    return place;
}

void hands_book_on_asked(hands_book *book, const ev_head *head, const landing_asked *event, ev_bytes tail) {
    (void)head;
    if (event->form != LANDING_FORM_GREEN || event->use == LANDING_USE_CHECK) return;
    if (tail.len != event->question_bytes || tail.len > LANDING_QUESTION_BYTES_MOST) return;
    hands_question *row = place_for_question(book);
    memset(row, 0, sizeof *row);
    row->build = event->build;
    row->project = event->project;
    row->limit_ms = event->limit_ms;
    row->not_machines = event->not_machines;
    row->fresh = event->fresh;
    row->text_bytes = tail.len;
    memcpy(row->key, event->key, sizeof row->key);
    memcpy(row->question, event->question, sizeof row->question);
    if (tail.len != 0) memcpy(row->text, tail.bytes, tail.len);
}

void hands_book_on_fit_wanted(hands_book *book, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail) {
    hands_desk_on_fit_wanted(&book->desk, head, event, tail);
    hands_desk_belongs(&book->desk, head->seq, hands_project_of_rows(book, event, tail));
}

void hands_book_on_opened(hands_book *book, const ev_head *head, const landing_opened *event, ev_bytes tail) {
    hands_desk_on_opened(&book->desk, head, event, tail);
}

void hands_book_on_run_over(hands_book *book, const ev_head *head, const landing_run_over *event) {
    hands_desk_on_run_over(&book->desk, head, event);
}

void hands_book_on_fitted(hands_book *book, const ev_head *head, const landing_fitted *event) {
    hands_desk_on_fitted(&book->desk, head, event);
}

static void forget_landed(hands_book *book, const hands_order *row) {
    for (uint32_t index = 0; index < row->count; index++) {
        hands_change *change = hands_change_row(book, row->named[index].change);
        if (change != NULL && change->version == row->named[index].version) memset(change, 0, sizeof *change);
    }
}

void hands_book_on_said(hands_book *book, const ev_head *head, const landing_said *event) {
    const hands_order *row = hands_find(&book->desk, event->order);
    bool lands = event->result == LANDING_SAID_DONE || event->result == LANDING_SAID_WAS_DONE;
    if (row != NULL && lands && row->form == HANDS_MOVE) forget_landed(book, row);
    hands_desk_on_said(&book->desk, head, event);
}

void hands_book_on_blob_close(hands_book *book, const ev_head *head, const io_blob_close *event) {
    hands_desk_on_blob_close(&book->desk, head, event);
}

void hands_book_on_blob_stored(hands_book *book, const ev_head *head, const io_blob_stored *event) {
    hands_desk_on_blob_stored(&book->desk, head, event);
}

void hands_book_on_start_wanted(hands_book *book, const ev_head *head, const proc_start_wanted *event) {
    hands_desk_on_start_wanted(&book->desk, head, event);
}

void hands_book_on_output_stored(hands_book *book, const ev_head *head, const proc_output_stored *event) {
    hands_desk_on_output_stored(&book->desk, head, event);
}

void hands_book_on_clock_tick(hands_book *book, const ev_head *head, const clock_tick *event) {
    hands_desk_on_clock_tick(&book->desk, head, event);
}

void hands_book_on_clock_wake(hands_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->desk.wake_s = clockwake_fold(book->desk.wake_s, event);
}

void hands_book_on_started(hands_book *book, const ev_head *head, const ev_started *event) {
    hands_desk_on_started(&book->desk, head, event);
}
