#include <string.h>

#include "lib/mod/relbook/catalog/src/relbook_inner.h"

static const relbook_pair *serving(const relbook_system *system) {
    return system->now.live != 0u ? &system->now : &system->before;
}

relbook_pair *relbook_serving(relbook_system *system) {
    return system->now.live != 0u ? &system->now : &system->before;
}

static bool is_live(const relbook_pair *pair, uint64_t release) {
    return pair->live != 0u && release != 0u && pair->release == release;
}

static uint32_t serving_place(const relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = 0;
    while (place < RELBOOK_SYSTEMS &&
           (book->systems[place].project != project || !is_live(serving(&book->systems[place]), release))) place++;
    return place;
}

static bool next_is_with_all(const relbook_book *book, uint32_t place) {
    uint32_t running = book->systems[place].now.live == 0u ? relbook_running(book, place) : book->count;
    return running < book->count && book->rows[running].stage >= RELEASE_TO_ALL;
}

const relbook_pair *relbook_live(const relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = serving_place(book, project, release);
    return place < RELBOOK_SYSTEMS && !next_is_with_all(book, place) ? serving(&book->systems[place]) : NULL;
}

uint32_t relbook_live_place(const relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = serving_place(book, project, release);
    return place < RELBOOK_SYSTEMS && book->systems[place].now.live != 0u ? place : RELBOOK_SYSTEMS;
}

uint32_t relbook_stopped_live(const relbook_book *book) {
    uint32_t place = 0;
    while (place < RELBOOK_SYSTEMS && (book->systems[place].now.live == 0u || book->systems[place].now.result == 0u)) place++;
    return place;
}

static const uint8_t *version_in(const relbook_system *system, uint64_t release) {
    if (system->now.release == release) return system->now.new_digest;
    return system->before.release == release ? system->before.new_digest : NULL;
}

const uint8_t *relbook_version_of(const relbook_book *book, uint32_t project, uint64_t release) {
    const relbook_ended *entry = relbook_end_of(book, project, release);
    const uint8_t *digest = NULL;
    if (release == 0u) return NULL;
    if (entry != NULL && !relbook_no_digest(entry->new_digest)) return entry->new_digest;
    for (uint32_t place = 0; place < RELBOOK_SYSTEMS && digest == NULL; place++) {
        if (book->systems[place].project == project) digest = version_in(&book->systems[place], release);
    }
    return digest;
}

static void mark(relbook_pair *pair, uint8_t result, uint8_t reason) {
    if (pair->result != 0u) return;
    pair->result = result;
    pair->reason = reason;
}

void relbook_stop_served(relbook_system *system, uint8_t result, uint8_t reason) {
    mark(relbook_serving(system), result, reason);
    if (system->now.live == 0u) mark(&system->now, RELEASE_TAKEN_BACK, RELEASE_BELOW_WAS_STOPPED);
}

static void mark_below(relbook_book *book, const release_ended *end) {
    for (uint32_t place = 0; place < RELBOOK_SYSTEMS; place++) {
        relbook_system *system = &book->systems[place];
        if (system->project == end->project && is_live(&system->before, end->release)) mark(&system->before, end->result, end->reason);
    }
}

void relbook_stop_version(relbook_book *book, const release_ended *end) {
    uint32_t place = serving_place(book, end->project, end->release);
    const uint8_t *digest = relbook_version_of(book, end->project, end->release);
    if (place < RELBOOK_SYSTEMS && !next_is_with_all(book, place)) {
        relbook_stop_served(&book->systems[place], end->result, end->reason);
        return;
    }
    if (digest != NULL) relbook_add_bar(book, digest);
    mark_below(book, end);
}
