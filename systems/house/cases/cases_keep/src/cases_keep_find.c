#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_keep/cases_keep.h"

static const uint64_t mix_step = 0x9e3779b97f4a7c15u;
static const uint64_t mix_first = 0xbf58476d1ce4e5b9u;
static const uint64_t mix_second = 0x94d049bb133111ebu;

enum { MIX_SHIFT_FIRST = 30, MIX_SHIFT_SECOND = 27, MIX_SHIFT_LAST = 31, ID_SHIFT = 32, YEAR_CASES = 1000, YEAR_FIRST = 2000,
       YEAR_LAST = 2099 };

uint64_t cases_keep_mix(uint64_t value) {
    uint64_t mixed = value + mix_step;
    mixed = (mixed ^ (mixed >> MIX_SHIFT_FIRST)) * mix_first;
    mixed = (mixed ^ (mixed >> MIX_SHIFT_SECOND)) * mix_second;
    return mixed ^ (mixed >> MIX_SHIFT_LAST);
}

static bool night_holds(int32_t night) {
    return night == 0 || (night >= CASES_DAY_MIN && night <= CASES_DAY_MAX);
}

static bool kinds_hold(const cases_case_set *event) {
    if (event->status < CASES_STATUS_OPEN || event->status > CASES_STATUS_CLOSED) return false;
    if (event->place < CASES_PLACE_INSIDE || event->place > CASES_PLACE_OUTSIDE) return false;
    return event->reason >= CASES_REASON_LEGAL_EVIDENCE && event->reason <= CASES_REASON_STATED;
}

static bool number_holds(uint32_t number) {
    return number >= CASES_NUMBER_MIN && number <= CASES_NUMBER_MAX && number % YEAR_CASES != 0u;
}

bool cases_keep_accepts(const cases_case_set *event, uint32_t tail_bytes) {
    if (event->case_id == 0u || event->editor == 0u || !kinds_hold(event) || !night_holds(event->night)) return false;
    if (!number_holds(event->number)) return false;
    if (event->title_bytes < CASES_TITLE_MIN || event->title_bytes > CASES_TITLE_MAX) return false;
    if (event->description_bytes > CASES_DESCRIPTION_MAX) return false;
    return (uint32_t)event->title_bytes + event->description_bytes == tail_bytes;
}

uint32_t cases_keep_count(const cases_book *book) {
    return book->count < CASES_KEEP_CASES ? book->count : CASES_KEEP_CASES;
}

uint32_t cases_keep_grant_count(const cases_book *book) {
    return book->grant_count < CASES_KEEP_GRANTS ? book->grant_count : CASES_KEEP_GRANTS;
}

const cases_keep_case *cases_keep_find(const cases_book *book, uint32_t case_id) {
    uint32_t count = 0;
    if (book == NULL || case_id == 0u) return NULL;
    count = cases_keep_count(book);
    for (uint32_t index = 0; index < count; index++) {
        if (book->cases[index].case_id == case_id) return &book->cases[index];
    }
    return NULL;
}

const cases_keep_grant *cases_keep_grant_of(const cases_book *book, uint32_t case_id, uint32_t person) {
    uint32_t count = cases_keep_grant_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const cases_keep_grant *grant = &book->grants[index];
        if (grant->case_id == case_id && grant->person == person) return grant;
    }
    return NULL;
}

uint32_t cases_keep_case_grants(const cases_book *book, uint32_t case_id) {
    uint32_t count = cases_keep_grant_count(book);
    uint32_t held = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (book->grants[index].case_id == case_id) held++;
    }
    return held;
}

uint32_t cases_keep_new_id(const cases_book *book, uint64_t salt) {
    uint64_t value = book->seed ^ salt;
    for (uint32_t tries = 0; tries < CASES_KEEP_ID_TRIES; tries++) {
        uint32_t candidate = 0;
        value = cases_keep_mix(value);
        candidate = (value >> ID_SHIFT) & UINT32_MAX;
        if (candidate != 0u && cases_keep_find(book, candidate) == NULL) return candidate;
    }
    return 0;
}

uint32_t cases_keep_next_number(const cases_book *book, uint32_t year) {
    uint32_t count = cases_keep_count(book);
    uint32_t last = 0;
    if (year < YEAR_FIRST || year > YEAR_LAST) return 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t number = book->cases[index].number;
        if (number / YEAR_CASES == year && number % YEAR_CASES > last) last = number % YEAR_CASES;
    }
    return last + 1u < YEAR_CASES ? year * YEAR_CASES + last + 1u : 0u;
}

void cases_keep_facts(const cases_book *book, uint32_t case_id, house_case_facts *facts) {
    const cases_keep_case *found = cases_keep_find(book, case_id);
    uint32_t count = cases_keep_grant_count(book);
    memset(facts, 0, sizeof *facts);
    facts->case_id = case_id;
    facts->erased = found == NULL || found->erased != 0u;
    for (uint32_t index = 0; index < count && facts->grant_count < HOUSE_GRANTS_MAX; index++) {
        const cases_keep_grant *grant = &book->grants[index];
        if (grant->case_id != case_id) continue;
        facts->grants[facts->grant_count] = (house_grant){.person = grant->person, .end_day = grant->end_day, .level = grant->level,
                                                          .ends = grant->end_day != 0};
        facts->grant_count++;
    }
}
