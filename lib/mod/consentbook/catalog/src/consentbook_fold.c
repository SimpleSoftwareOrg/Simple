#include <string.h>

#include "lib/mod/consentbook/catalog/src/consentbook_inner.h"

static void count_one(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static uint32_t place_for(consentbook_book *book, const consentbook_person *person) {
    uint32_t place = consentbook_place(book, person);
    if (place < CONSENTBOOK_PERSONS_MOST || book->count >= CONSENTBOOK_PERSONS_MOST) return place;
    place = book->count;
    book->entries[place].person = *person;
    slotindex_add(&book->index, slotindex_of_number(person->number), place);
    book->count++;
    return place;
}

static bool is_answer(const consentbook_answered *event) {
    if (event->sorts < CONSENTBOOK_USE || event->sorts > CONSENTBOOK_USE_AND_TAPS) return false;
    return event->answer == CONSENTBOOK_YES || event->answer == CONSENTBOOK_NO;
}

void consentbook_book_on_answered(consentbook_book *book, const ev_head *head, const consentbook_answered *event) {
    const consentbook_person person = {.number = event->person, .person_class = event->person_class};
    consentbook_answer given = {.time_us = head->time_us, .answer = event->answer};
    uint32_t place = CONSENTBOOK_PERSONS_MOST;
    if (consentbook_person_known(&person) && is_answer(event)) place = place_for(book, &person);
    if (place == CONSENTBOOK_PERSONS_MOST) {
        count_one(&book->ignored);
        return;
    }
    memcpy(given.text, event->text, sizeof given.text);
    consentbook_put_language(given.language, event->language);
    if ((event->sorts & CONSENTBOOK_USE) != 0) book->entries[place].answers[0] = given;
    if ((event->sorts & CONSENTBOOK_TAPS) != 0) book->entries[place].answers[1] = given;
}

void consentbook_book_on_refused(consentbook_book *book, const ev_head *head, const consentbook_refused *event) {
    (void)head;
    if (event->why < CONSENTBOOK_SWITCH_OFF || event->why > CONSENTBOOK_FULL) {
        count_one(&book->ignored);
        return;
    }
    count_one(&book->refused[event->why - CONSENTBOOK_SWITCH_OFF]);
}

void consentbook_book_on_switched(consentbook_book *book, const ev_head *head, const consentbook_switched *event) {
    (void)head;
    if (event->person_class != CONSENTBOOK_STAFF && event->person_class != CONSENTBOOK_GUEST) {
        count_one(&book->ignored);
        return;
    }
    book->switched[event->person_class - CONSENTBOOK_STAFF] = *event;
}

static void take_out(consentbook_book *book, uint32_t place) {
    const uint32_t last = book->count - 1u;
    const uint32_t bucket = slotindex_of_number(book->entries[last].person.number);
    slotindex_drop(&book->index, slotindex_of_number(book->entries[place].person.number), place);
    if (place != last) {
        slotindex_drop(&book->index, bucket, last);
        book->entries[place] = book->entries[last];
        slotindex_add(&book->index, bucket, place);
    }
    memset(&book->entries[last], 0, sizeof book->entries[last]);
    book->count = last;
}

void consentbook_book_on_forgotten(consentbook_book *book, const ev_head *head, const consentbook_forgotten *event) {
    const consentbook_person person = {.number = event->person, .person_class = event->person_class};
    uint32_t place;
    (void)head;
    if (!consentbook_person_known(&person)) {
        count_one(&book->ignored);
        return;
    }
    place = consentbook_place(book, &person);
    if (place < book->count) take_out(book, place);
}
