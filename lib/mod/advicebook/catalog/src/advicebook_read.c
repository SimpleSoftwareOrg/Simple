#include "lib/base/core/units.h"
#include "lib/mod/advicebook/catalog/src/advicebook_inner.h"

static const uint64_t rest_us = (uint64_t)ADVICEBOOK_REST_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

static bool rested(const advicebook_entry *entry, int64_t now_us) {
    if (entry->state != ADVICEBOOK_NOT_NOW || now_us < entry->answered_us) return false;
    return (uint64_t)now_us - (uint64_t)entry->answered_us >= rest_us;
}

static uint32_t place_of(const advicebook_book *book, uint64_t digest) {
    uint32_t place = 0;
    while (place < ADVICEBOOK_KNOWN_MOST) {
        const advicebook_entry *entry = &book->entries[place];
        if (entry->state != ADVICEBOOK_FREE && entry->made.digest == digest) break;
        place++;
    }
    return place;
}

static bool goes_before(const advicebook_entry *entry, const advicebook_entry *other) {
    if (other->state == ADVICEBOOK_FREE) return false;
    return entry->state == ADVICEBOOK_FREE || entry->answered_us < other->answered_us;
}

uint32_t advicebook_place(const advicebook_book *book, const advicebook_question *question) {
    uint32_t best = place_of(book, question->digest);
    if (best < ADVICEBOOK_KNOWN_MOST) return best;
    for (uint32_t place = 0; place < ADVICEBOOK_KNOWN_MOST; place++) {
        const advicebook_entry *entry = &book->entries[place];
        if (entry->state != ADVICEBOOK_FREE && !rested(entry, question->time_us)) continue;
        if (best == ADVICEBOOK_KNOWN_MOST || goes_before(entry, &book->entries[best])) best = place;
    }
    return best;
}

static uint32_t open_in(const advicebook_book *book) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < ADVICEBOOK_KNOWN_MOST; place++) count += book->entries[place].state == ADVICEBOOK_OPEN ? 1u : 0u;
    return count;
}

static advicebook_asking asked_before(const advicebook_entry *entry, int64_t now_us) {
    if (entry->state == ADVICEBOOK_OPEN) return ADVICEBOOK_IS_OPEN;
    if (entry->state == ADVICEBOOK_MAKE_A_REQUEST) return ADVICEBOOK_IS_REQUESTED;
    if (entry->state == ADVICEBOOK_RARE_BUT_NEEDED) return ADVICEBOOK_IS_NEEDED;
    return rested(entry, now_us) ? ADVICEBOOK_IS_NEW : ADVICEBOOK_IS_RESTING;
}

advicebook_asking advicebook_judge(const advicebook_book *book, const advicebook_question *question) {
    uint32_t place = place_of(book, question->digest);
    if (place < ADVICEBOOK_KNOWN_MOST) {
        advicebook_asking before = asked_before(&book->entries[place], question->time_us);
        if (before != ADVICEBOOK_IS_NEW) return before;
    }
    if (open_in(book) >= ADVICEBOOK_OPEN_MOST) return ADVICEBOOK_TOO_MANY_OPEN;
    return advicebook_place(book, question) < ADVICEBOOK_KNOWN_MOST ? ADVICEBOOK_IS_NEW : ADVICEBOOK_BOOK_FULL;
}

advicebook_asking advicebook_may_ask(const advicebook_book *book, const advicebook_found *event, ev_bytes tail, int64_t time_us) {
    advicebook_question question = {.time_us = time_us};
    advicebook_asking checked = advicebook_check(&event->figures, tail);
    if (checked != ADVICEBOOK_IS_NEW) return checked;
    question.digest = advicebook_digest(&event->figures, tail);
    return advicebook_judge(book, &question);
}

const advicebook_entry *advicebook_find(const advicebook_book *book, uint64_t number) {
    for (uint32_t place = 0; place < ADVICEBOOK_KNOWN_MOST; place++) {
        const advicebook_entry *entry = &book->entries[place];
        if (entry->state != ADVICEBOOK_FREE && entry->made.number == number) return entry;
    }
    return NULL;
}

advicebook_answer advicebook_may_answer(const advicebook_book *book, const advicebook_answered *event, int64_t time_us) {
    const advicebook_entry *entry = advicebook_find(book, event->number);
    if (entry == NULL) return ADVICEBOOK_UNKNOWN_NUMBER;
    if (entry->state != ADVICEBOOK_OPEN) return ADVICEBOOK_IS_CLOSED;
    if (event->person == 0) return ADVICEBOOK_WITHOUT_PERSON;
    if (event->answer < ADVICEBOOK_MAKE_A_REQUEST || event->answer > ADVICEBOOK_NOT_NOW) return ADVICEBOOK_UNKNOWN_WORD;
    return event->answer == ADVICEBOOK_NOT_NOW && time_us == INT64_MIN ? ADVICEBOOK_WITHOUT_TIME : ADVICEBOOK_TAKEN;
}

advicebook_answer advicebook_may_go(const advicebook_book *book, const advicebook_gone *event) {
    const advicebook_entry *entry = advicebook_find(book, event->number);
    if (entry == NULL) return ADVICEBOOK_UNKNOWN_NUMBER;
    if (entry->state != ADVICEBOOK_OPEN && entry->state != ADVICEBOOK_MAKE_A_REQUEST) return ADVICEBOOK_IS_CLOSED;
    return event->why == ADVICEBOOK_ELEMENT_GONE || event->why == ADVICEBOOK_USED_NOW ? ADVICEBOOK_TAKEN : ADVICEBOOK_UNKNOWN_WORD;
}

const advicebook_entry *advicebook_request(const advicebook_book *book, const advicebook_answered *event, int64_t time_us) {
    if (event->answer != ADVICEBOOK_MAKE_A_REQUEST) return NULL;
    return advicebook_may_answer(book, event, time_us) == ADVICEBOOK_TAKEN ? advicebook_find(book, event->number) : NULL;
}

uint32_t advicebook_list(const advicebook_book *book, uint8_t state, const advicebook_entry **list, uint32_t room) {
    uint32_t found = 0;
    for (uint32_t place = 0; place < ADVICEBOOK_KNOWN_MOST && found < room; place++) {
        if (state == ADVICEBOOK_FREE || book->entries[place].state != state) continue;
        list[found] = &book->entries[place];
        found++;
    }
    return found;
}

core_str_t advicebook_screen(const advicebook_entry *entry) {
    return (core_str_t){entry->text, entry->made.figures.screen_bytes};
}

core_str_t advicebook_element(const advicebook_entry *entry) {
    return (core_str_t){entry->text + entry->made.figures.screen_bytes, entry->made.figures.element_bytes};
}

core_str_t advicebook_sentence(const advicebook_entry *entry) {
    const advicebook_figures *figures = &entry->made.figures;
    return (core_str_t){entry->text + figures->screen_bytes + figures->element_bytes, figures->sentence_bytes};
}
