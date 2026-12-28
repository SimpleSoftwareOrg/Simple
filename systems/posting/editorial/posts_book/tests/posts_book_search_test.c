#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts_book/posts_book_fold.h"

enum {
    POSTS_SEARCH_SEEDS = 3,
    POSTS_SEARCH_BOOKS = 200,
    POSTS_SEARCH_CANDIDATES = 6,
    POSTS_SEARCH_HEAD = 0x55667788u,
    POSTS_SEARCH_INVALID_STATE = 7
};

static posts_state posts_book_search_state;
static size_t posts_book_search_touched[POSTS_CAP];
static size_t posts_book_search_touched_count;

static uint64_t posts_book_search_next(uint64_t *state) {
    *state = *state * 6364136223846793005ULL + 1442695040888963407ULL;
    return *state;
}

static uint32_t posts_book_search_low32(uint64_t value) {
    uint64_t masked = value & UINT32_MAX;
    uint32_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static uint8_t posts_book_search_low8(uint64_t value) {
    uint64_t masked = value & UINT8_MAX;
    uint8_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static void posts_book_search_make_id(uint8_t ident[EDITORIAL_ID_BYTES], uint64_t head, uint64_t tail) {
    memset(ident, 0, EDITORIAL_ID_BYTES);
    memcpy(ident, &head, sizeof head);
    memcpy(ident + sizeof head, &tail, sizeof tail);
}

static void posts_book_search_clear(void) {
    for (size_t index = 0; index < posts_book_search_touched_count; index++) {
        size_t slot = posts_book_search_touched[index];
        memset(&posts_book_search_state.entries[slot], 0, sizeof posts_book_search_state.entries[slot]);
    }
    posts_book_search_touched_count = 0;
}

static void posts_book_search_put(size_t slot, const uint8_t *ident, uint8_t state) {
    posts_entry *entry = &posts_book_search_state.entries[slot];
    memset(entry, 0, sizeof *entry);
    memcpy(entry->post_id, ident, EDITORIAL_ID_BYTES);
    entry->state = state;
    posts_book_search_touched[posts_book_search_touched_count] = slot;
    posts_book_search_touched_count += 1u;
}

static posts_slot posts_book_search_old_find_slot(const uint8_t ident[EDITORIAL_ID_BYTES]) {
    posts_slot result = {0, false};
    for (size_t index = 0; index < POSTS_CAP; index++) {
        if (!posts_valid_state(posts_book_search_state.entries[index].state)) continue;
        if (memcmp(posts_book_search_state.entries[index].post_id, ident, EDITORIAL_ID_BYTES) == 0) {
            result.index = index;
            result.found = true;
            return result;
        }
    }
    return result;
}

static uint32_t posts_book_search_count_matches(const uint8_t ident[EDITORIAL_ID_BYTES]) {
    uint32_t matches = 0;
    for (size_t index = 0; index < POSTS_CAP; index++) {
        if (!posts_valid_state(posts_book_search_state.entries[index].state)) continue;
        if (memcmp(posts_book_search_state.entries[index].post_id, ident, EDITORIAL_ID_BYTES) == 0) matches += 1u;
    }
    return matches;
}

static uint32_t posts_book_search_count_bits(uint32_t mask) {
    uint32_t bits = 0;
    for (uint32_t bit = 0; bit < POSTS_SEARCH_CANDIDATES; bit++) bits += (mask >> bit) & 1u;
    return bits;
}

static void t_posts_search_first_place_wins_with_prefix_and_duplicates(ctest_t *test) {
    uint8_t first[EDITORIAL_ID_BYTES];
    uint8_t other[EDITORIAL_ID_BYTES];
    uint8_t missing[EDITORIAL_ID_BYTES];
    posts_slot result;
    posts_book_search_clear();
    posts_book_search_make_id(first, POSTS_SEARCH_HEAD, 11);
    posts_book_search_make_id(other, POSTS_SEARCH_HEAD, 12);
    posts_book_search_make_id(missing, POSTS_SEARCH_HEAD, 13);
    posts_book_search_put(13, first, EDITORIAL_POST_DRAFT);
    posts_book_search_put(70, other, EDITORIAL_POST_APPROVED_STATE);
    posts_book_search_put(900, first, EDITORIAL_POST_SCHEDULED_STATE);
    posts_book_search_put(1500, first, EDITORIAL_POST_WITHDRAWN_STATE);
    posts_book_search_put(42, first, 0u);
    posts_book_search_put(43, first, POSTS_SEARCH_INVALID_STATE);
    CHECK_EQ_U64(test, posts_book_search_count_matches(first), 3u);
    result = posts_find_slot(&posts_book_search_state, first);
    CHECK(test, result.found);
    CHECK_EQ_U64(test, result.index, 13u);
    result = posts_book_search_old_find_slot(first);
    CHECK(test, result.found);
    CHECK_EQ_U64(test, result.index, 13u);
    result = posts_find_slot(&posts_book_search_state, other);
    CHECK(test, result.found);
    CHECK_EQ_U64(test, result.index, 70u);
    result = posts_find_slot(&posts_book_search_state, missing);
    CHECK(test, !result.found);
    CHECK(test, posts_find(&posts_book_search_state, first) == &posts_book_search_state.entries[13]);
}

static uint32_t posts_book_search_fill_random(uint64_t seed, uint32_t book) {
    uint32_t present = 0;
    uint32_t used = book % 13u + 1u;
    uint64_t state = seed * 4000u + book;
    if (book == POSTS_SEARCH_BOOKS - 1u) used = POSTS_CAP;
    for (uint32_t step = 0; step < used; step++) {
        uint8_t ident[EDITORIAL_ID_BYTES];
        size_t slot;
        uint32_t body;
        uint8_t post_state;
        state = posts_book_search_next(&state);
        slot = book == POSTS_SEARCH_BOOKS - 1u ? step : state % POSTS_CAP;
        state = posts_book_search_next(&state);
        body = book == POSTS_SEARCH_BOOKS - 1u ? step % POSTS_SEARCH_CANDIDATES
                                               : posts_book_search_low32(state) % POSTS_SEARCH_CANDIDATES;
        post_state = book == POSTS_SEARCH_BOOKS - 1u ? posts_book_search_low8(step % 6u + 1u)
                                                     : posts_book_search_low8((state >> 16) % 6u + 1u);
        if (posts_book_search_state.entries[slot].state != 0) continue;
        posts_book_search_make_id(ident, ((uint64_t)POSTS_SEARCH_HEAD << 32) ^ (seed << 20) ^ book, body);
        posts_book_search_put(slot, ident, post_state);
        present |= 1u << body;
    }
    return present;
}

static void posts_book_search_check(ctest_t *test, uint64_t seed, uint32_t book) {
    for (uint32_t body = 0; body < POSTS_SEARCH_CANDIDATES + 10u; body++) {
        uint8_t ident[EDITORIAL_ID_BYTES];
        posts_slot result;
        posts_slot old_result;
        posts_book_search_make_id(ident, ((uint64_t)POSTS_SEARCH_HEAD << 32) ^ (seed << 20) ^ book, body);
        result = posts_find_slot(&posts_book_search_state, ident);
        old_result = posts_book_search_old_find_slot(ident);
        CHECK_EQ_U64(test, result.found, old_result.found);
        if (old_result.found) CHECK_EQ_U64(test, result.index, old_result.index);
    }
}

static void t_posts_search_random_books_match_old_loop(ctest_t *test) {
    for (uint64_t seed = 1; seed <= POSTS_SEARCH_SEEDS; seed++) {
        for (uint32_t book = 0; book < POSTS_SEARCH_BOOKS; book++) {
            uint32_t present;
            posts_book_search_clear();
            present = posts_book_search_fill_random(seed, book);
            posts_book_search_check(test, seed, book);
            CHECK(test, posts_book_search_count_bits(present) > 0);
        }
    }
}

static void t_posts_search_random_hit_count_is_pinned(ctest_t *test) {
    uint8_t ident[EDITORIAL_ID_BYTES];
    posts_book_search_clear();
    posts_book_search_make_id(ident, POSTS_SEARCH_HEAD, 7);
    posts_book_search_put(3, ident, EDITORIAL_POST_DRAFT);
    posts_book_search_put(4, ident, EDITORIAL_POST_APPROVED_STATE);
    posts_book_search_put(5, ident, EDITORIAL_POST_SCHEDULED_STATE);
    posts_book_search_put(6, ident, EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK_EQ_U64(test, posts_book_search_count_matches(ident), 4u);
    CHECK_EQ_U64(test, posts_find_slot(&posts_book_search_state, ident).index, 3u);
    ident[15] = 8u;
    CHECK(test, !posts_find_slot(&posts_book_search_state, ident).found);
}

CTEST_SUITE("posts_book_search",
            {"first_place_wins_with_prefix_and_duplicates", t_posts_search_first_place_wins_with_prefix_and_duplicates},
            {"random_books_match_old_loop", t_posts_search_random_books_match_old_loop},
            {"random_hit_count_is_pinned", t_posts_search_random_hit_count_is_pinned})
