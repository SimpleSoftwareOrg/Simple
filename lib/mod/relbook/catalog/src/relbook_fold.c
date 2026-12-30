#include <string.h>

#include "lib/mod/relbook/catalog/src/relbook_inner.h"

static const uint8_t nobody[RELEASE_MARK_BYTES];

void relbook_book_on_person_found(relbook_book *book, const ev_head *head, const release_person_found *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    (void)head;
    if (row == NULL || row->customer != 0u || memcmp(row->mark, nobody, sizeof nobody) == 0) return;
    row->customer = event->customer;
}

void relbook_book_on_copy_ready(relbook_book *book, const ev_head *head, const release_copy_ready *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    (void)head;
    if (row != NULL) row->copy_until_us = event->until_us;
}

static void begin_step(relbook_row *row, const ev_head *head, const release_moved *event) {
    row->step = event->step;
    row->stage = event->stage;
    row->parts = event->share;
    row->value = event->value;
    row->property = event->property;
    row->begun_us = head->time_us;
    row->step_compared = 0;
    row->differed = 0;
    row->asked = RELBOOK_NOT_ASKED;
    row->held = 0;
    row->rebased = 0;
    memset(&row->judged, 0, sizeof row->judged);
}

static void begin_release(relbook_system *system, const relbook_row *row) {
    system->before = system->now;
    system->now.release = row->release;
    system->now.live = 0;
    system->now.result = 0;
    system->now.reason = 0;
    memcpy(system->now.old_digest, row->old_digest, sizeof system->now.old_digest);
    memcpy(system->now.new_digest, row->new_digest, sizeof system->now.new_digest);
}

void relbook_book_on_moved(relbook_book *book, const ev_head *head, const release_moved *event) {
    uint32_t place = relbook_place(book, event->project, event->release);
    if (place == book->count || !relbook_has_turn(book, place)) return;
    if (event->step != book->rows[place].step + 1u || event->step > book->rows[place].step_count) return;
    if (event->step == 1u && !relbook_from_served(book, &book->rows[place])) return;
    if (event->step == 1u) begin_release(&book->systems[book->rows[place].system], &book->rows[place]);
    begin_step(&book->rows[place], head, event);
}

void relbook_book_on_yes_wanted(relbook_book *book, const ev_head *head, const release_yes_wanted *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    (void)head;
    if (row == NULL || event->step != row->step + 1u) return;
    row->told_step = event->step;
    row->told_why = event->why;
}

void relbook_book_on_agreed(relbook_book *book, const ev_head *head, const release_agreed *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    (void)head;
    relbook_note_yes(book, event->what, event->number);
    if (relbook_may_agree(book, event) != RELBOOK_COUNTS) return;
    row->agreed_step = event->step;
    row->agreed_by = event->person;
    row->agreed_numbers[event->step - 1u] = event->number;
    row->agreed_what[event->step - 1u] = event->what;
}

void relbook_book_on_stop_asked(relbook_book *book, const ev_head *head, const release_stop_asked *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    relbook_ended *ended = relbook_ended_at(book, event->project, event->release);
    release_ended end = {.release = event->release, .project = event->project, .result = RELEASE_TAKEN_BACK,
                         .reason = RELEASE_A_WORD};
    (void)head;
    relbook_note_yes(book, event->question_what, event->question);
    if (event->from_whom == RELEASE_FROM_PERSON && event->person == 0u) return;
    if (row != NULL) {
        row->stop = *event;
        return;
    }
    if (ended != NULL && relbook_live(book, event->project, event->release) != NULL) ended->stop = *event;
    if (event->why == RELEASE_SEND_BACK) end.result = RELEASE_SENT_BACK;
    relbook_stop_version(book, &end);
}

void relbook_book_on_differed(relbook_book *book, const ev_head *head, const release_differed *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    (void)head;
    if (row != NULL && row->differed < UINT32_MAX) row->differed++;
}

void relbook_book_on_stopped(relbook_book *book, const ev_head *head, const release_stopped *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    relbook_ended *ended = relbook_ended_at(book, event->project, event->release);
    release_ended end = {.release = event->release, .project = event->project, .result = RELEASE_TAKEN_BACK,
                         .reason = RELEASE_THE_GUARD};
    (void)head;
    if (row != NULL) {
        row->stopped = *event;
        return;
    }
    if (ended != NULL && relbook_live(book, event->project, event->release) != NULL) ended->stopped = *event;
    relbook_stop_version(book, &end);
}

void relbook_book_on_figures_wanted(relbook_book *book, const ev_head *head, const release_figures_wanted *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    (void)head;
    if (row == NULL || event->step != row->step || event->round != row->round) return;
    row->asked = event->answers != 0u || event->judge != 0u || event->named != 0u ? RELBOOK_ASKED_WORDS : RELBOOK_ASKED_READY;
}

static bool words_hold(const relbook_row *row, const release_figures *event) {
    const relbook_step *step = relbook_standing(row);
    if (relbook_unless_good(row)) return true;
    if (row->step_compared < step->answers) return false;
    return (step->words & RELBOOK_NAMED) == 0u || event->named != 0u;
}

static uint8_t judged_of(const relbook_row *row, const release_figures *event) {
    if (event->judged == RELEASE_JUDGED_WORSE) return RELEASE_JUDGED_WORSE;
    if (event->judged == RELEASE_NOT_JUDGED || row->step_compared < relbook_standing(row)->answers) return RELEASE_JUDGED_TOO_FEW;
    return event->judged;
}

static void take_answer(relbook_row *row, const release_figures *event) {
    bool words = row->asked == RELBOOK_ASKED_WORDS;
    row->asked = RELBOOK_NOT_ASKED;
    if (!words || !words_hold(row, event)) return;
    row->held = 1;
    if ((relbook_standing(row)->words & RELBOOK_GOOD) == 0u) return;
    row->judged = *event;
    row->judged.judged = judged_of(row, event);
}

void relbook_book_on_figures(relbook_book *book, const ev_head *head, const release_figures *event) {
    relbook_row *row = relbook_row_of(book, event->project, event->release);
    (void)head;
    if (row == NULL) return;
    relbook_add(&row->compared, event->compared);
    relbook_add(&row->wanted, event->wanted);
    relbook_add(&row->wrong, event->wrong);
    row->due |= event->due;
    row->shown |= event->shown;
    if (event->step != row->step || event->round != row->round) return;
    relbook_add(&row->step_compared, event->compared);
    if (event->ready != 0u) take_answer(row, event);
}

void relbook_book_on_tick(relbook_book *book, const ev_head *head, const clock_tick *event) {
    (void)event;
    for (uint32_t place = 0; place < book->count; place++) {
        relbook_row *row = &book->rows[place];
        if (row->step > 0u && row->begun_us == INT64_MIN) row->begun_us = head->time_us;
    }
}

void relbook_book_on_started(relbook_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    for (uint32_t place = 0; place < book->count; place++) book->rows[place].asked = RELBOOK_NOT_ASKED;
}
