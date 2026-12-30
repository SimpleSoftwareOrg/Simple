#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications_book/publications_book.h"

enum {
    PUBLICATIONS_SEARCH_SEEDS = 3,
    PUBLICATIONS_SEARCH_BOOKS = 200,
    PUBLICATIONS_SEARCH_CANDIDATES = 6,
    PUBLICATIONS_SEARCH_HEAD = 0x22334455u
};

static publications_book publications_book_search_book;
static size_t publications_book_search_touched[PUBLICATIONS_CAP];
static size_t publications_book_search_touched_count;
static uint32_t publications_book_search_expected[PUBLICATIONS_SEARCH_CANDIDATES];

static uint64_t publications_book_search_next(uint64_t *state) {
    *state = *state * 6364136223846793005ULL + 1442695040888963407ULL;
    return *state;
}

static uint32_t publications_book_search_low32(uint64_t value) {
    uint64_t masked = value & UINT32_MAX;
    uint32_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static uint8_t publications_book_search_low8(uint64_t value) {
    uint64_t masked = value & UINT8_MAX;
    uint8_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static void publications_book_search_make_id(uint8_t ident[EDITORIAL_ID_BYTES], uint64_t head, uint64_t tail) {
    memset(ident, 0, EDITORIAL_ID_BYTES);
    memcpy(ident, &head, sizeof head);
    memcpy(ident + sizeof head, &tail, sizeof tail);
}

static void publications_book_search_clear(void) {
    for (size_t index = 0; index < publications_book_search_touched_count; index++) {
        publications_record *record = &publications_book_search_book.records[publications_book_search_touched[index]];
        memset(record, 0, sizeof *record);
    }
    publications_book_search_touched_count = 0;
    publications_book_search_book.count = 0;
}

static void publications_book_search_put(size_t slot, const uint8_t *ident, uint8_t state) {
    publications_record *record = &publications_book_search_book.records[slot];
    memset(record, 0, sizeof *record);
    memcpy(record->post_id, ident, EDITORIAL_ID_BYTES);
    record->state = state;
    publications_book_search_touched[publications_book_search_touched_count] = slot;
    publications_book_search_touched_count += 1u;
}

static uint32_t publications_book_search_old_next(const uint8_t ident[EDITORIAL_ID_BYTES], uint32_t from) {
    uint32_t count = publications_count(&publications_book_search_book);
    for (uint32_t slot = from; slot < count; slot++) {
        const publications_record *record = publications_at(&publications_book_search_book, slot);
        if (record != NULL && memcmp(record->post_id, ident, EDITORIAL_ID_BYTES) == 0) return slot;
    }
    return PUBLICATIONS_CAP;
}

static uint32_t publications_book_search_count_matches(const uint8_t ident[EDITORIAL_ID_BYTES]) {
    uint32_t matches = 0;
    uint32_t count = publications_count(&publications_book_search_book);
    for (uint32_t slot = 0; slot < count; slot++) {
        const publications_record *record = publications_at(&publications_book_search_book, slot);
        if (record != NULL && memcmp(record->post_id, ident, EDITORIAL_ID_BYTES) == 0) matches += 1u;
    }
    return matches;
}

static void t_publications_search_first_place_and_from_are_pinned(ctest_t *test) {
    uint8_t first[EDITORIAL_ID_BYTES];
    uint8_t other[EDITORIAL_ID_BYTES];
    uint8_t missing[EDITORIAL_ID_BYTES];
    publications_book_search_clear();
    publications_book_search_make_id(first, PUBLICATIONS_SEARCH_HEAD, 11);
    publications_book_search_make_id(other, PUBLICATIONS_SEARCH_HEAD, 12);
    publications_book_search_make_id(missing, PUBLICATIONS_SEARCH_HEAD, 13);
    publications_book_search_put(0, first, EDITORIAL_PUB_LIVE_STATE);
    publications_book_search_put(4, first, EDITORIAL_PUB_DUE_STATE);
    publications_book_search_put(6, first, 0u);
    publications_book_search_put(7, other, EDITORIAL_PUB_UNKNOWN_STATE);
    publications_book_search_put(9, first, EDITORIAL_PUB_WAITS_PERSON_STATE);
    publications_book_search_book.count = 12;
    CHECK_EQ_U64(test, publications_book_search_count_matches(first), 3u);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, first, 0u), 0u);
    CHECK_EQ_U64(test, publications_book_search_old_next(first, 0u), 0u);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, first, 1u), 4u);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, first, 4u), 4u);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, first, 5u), 9u);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, first, 10u), PUBLICATIONS_CAP);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, other, 0u), 7u);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, missing, 0u), PUBLICATIONS_CAP);
    CHECK_EQ_U64(test, publications_next_of(NULL, first, 0u), PUBLICATIONS_CAP);
    CHECK_EQ_U64(test, publications_next_of(&publications_book_search_book, NULL, 0u), PUBLICATIONS_CAP);
}

static uint32_t publications_book_search_fill_random(uint64_t seed, uint32_t book) {
    uint32_t state_count = book % 64u + 8u;
    uint32_t used = book % 13u + 1u;
    uint64_t state = seed * 5000u + book;
    size_t index;
    if (book == PUBLICATIONS_SEARCH_BOOKS - 1u) state_count = PUBLICATIONS_CAP;
    if (book == PUBLICATIONS_SEARCH_BOOKS - 1u) used = PUBLICATIONS_CAP;
    publications_book_search_book.count = state_count;
    for (index = 0; index < PUBLICATIONS_SEARCH_CANDIDATES; index++) publications_book_search_expected[index] = 0;
    for (uint32_t step = 0; step < used; step++) {
        uint8_t ident[EDITORIAL_ID_BYTES];
        size_t slot;
        uint32_t body;
        uint8_t record_state;
        state = publications_book_search_next(&state);
        slot = book == PUBLICATIONS_SEARCH_BOOKS - 1u ? step : publications_book_search_low32(state) % state_count;
        state = publications_book_search_next(&state);
        body = book == PUBLICATIONS_SEARCH_BOOKS - 1u ? step % PUBLICATIONS_SEARCH_CANDIDATES
                                                      : publications_book_search_low32(state) % PUBLICATIONS_SEARCH_CANDIDATES;
        record_state = publications_book_search_low8((state >> 16) % 6u + 1u);
        if (publications_book_search_book.records[slot].state != 0) continue;
        publications_book_search_make_id(ident, ((uint64_t)PUBLICATIONS_SEARCH_HEAD << 32) ^ (seed << 20) ^ book, body);
        publications_book_search_put(slot, ident, record_state);
        publications_book_search_expected[body] += 1u;
    }
    return used;
}

static void publications_book_search_check_one(ctest_t *test, uint64_t seed, uint32_t book, uint32_t body) {
    uint8_t ident[EDITORIAL_ID_BYTES];
    uint32_t from = 0;
    uint32_t hits = 0;
    publications_book_search_make_id(ident, ((uint64_t)PUBLICATIONS_SEARCH_HEAD << 32) ^ (seed << 20) ^ book, body);
    for (;;) {
        uint32_t found = publications_next_of(&publications_book_search_book, ident, from);
        uint32_t old_found = publications_book_search_old_next(ident, from);
        CHECK_EQ_U64(test, found, old_found);
        if (found >= PUBLICATIONS_CAP) break;
        CHECK(test, found >= from);
        hits += 1u;
        from = found + 1u;
    }
    if (body < PUBLICATIONS_SEARCH_CANDIDATES) {
        CHECK_EQ_U64(test, hits, publications_book_search_expected[body]);
    } else {
        CHECK_EQ_U64(test, hits, 0u);
    }
}

static void t_publications_search_random_books_match_old_loop(ctest_t *test) {
    for (uint64_t seed = 1; seed <= PUBLICATIONS_SEARCH_SEEDS; seed++) {
        for (uint32_t book = 0; book < PUBLICATIONS_SEARCH_BOOKS; book++) {
            publications_book_search_clear();
            (void)publications_book_search_fill_random(seed, book);
            for (uint32_t body = 0; body < PUBLICATIONS_SEARCH_CANDIDATES + 10u; body++) {
                publications_book_search_check_one(test, seed, book, body);
            }
        }
    }
}

CTEST_SUITE("publications_book_search",
            {"first_place_and_from_are_pinned", t_publications_search_first_place_and_from_are_pinned},
            {"random_books_match_old_loop", t_publications_search_random_books_match_old_loop})
