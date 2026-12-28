#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_book/posting_book.h"

enum {
    SEARCH_SEEDS = 3,
    SEARCH_BOOKS = 200,
    SEARCH_CANDIDATES = 6,
    SEARCH_PREFIX_HEAD = 0x11223344u
};

static posting_book_post posting_book_search_posts[POSTING_BOOK_POSTS];
static posting_book_pub posting_book_search_pubs[POSTING_BOOK_PUBS];
static size_t posting_book_search_touched_posts[POSTING_BOOK_POSTS];
static size_t posting_book_search_touched_pubs[POSTING_BOOK_PUBS];
static size_t posting_book_search_touched_post_count;
static size_t posting_book_search_touched_pub_count;

static const posting_book_pub *posting_book_search_old_online(const uint8_t *ident);
static bool posting_book_search_old_being_sent(const uint8_t *ident, uint32_t own_revision);
static const uint8_t *posting_book_search_old_other_send(const posting_book_send *send);

static uint64_t posting_book_search_next(uint64_t *state) {
    *state = *state * 6364136223846793005ULL + 1442695040888963407ULL;
    return *state;
}

static uint32_t posting_book_search_low32(uint64_t value) {
    uint64_t masked = value & UINT32_MAX;
    uint32_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static uint8_t posting_book_search_low8(uint64_t value) {
    uint64_t masked = value & UINT8_MAX;
    uint8_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static void posting_book_search_make_id(uint8_t ident[POSTING_BOOK_ID_BYTES], uint64_t head, uint64_t tail) {
    memset(ident, 0, POSTING_BOOK_ID_BYTES);
    memcpy(ident, &head, sizeof head);
    memcpy(ident + sizeof head, &tail, sizeof tail);
}

static void posting_book_search_clear_posts(void) {
    for (size_t index = 0; index < posting_book_search_touched_post_count; index++) {
        posting_book_search_posts[posting_book_search_touched_posts[index]].used = 0;
    }
    posting_book_search_touched_post_count = 0;
}

static void posting_book_search_clear_pubs(void) {
    for (size_t index = 0; index < posting_book_search_touched_pub_count; index++) {
        posting_book_search_pubs[posting_book_search_touched_pubs[index]].used = 0;
    }
    posting_book_search_touched_pub_count = 0;
}

static void posting_book_search_put_post(size_t slot, const uint8_t *ident) {
    posting_book_post *row = &posting_book_search_posts[slot];
    memset(row, 0, sizeof *row);
    memcpy(row->post_id, ident, POSTING_BOOK_ID_BYTES);
    row->used = 1;
    posting_book_search_touched_posts[posting_book_search_touched_post_count] = slot;
    posting_book_search_touched_post_count += 1u;
}

static void posting_book_search_put_pub(size_t slot, const uint8_t *ident, const uint8_t *post_ident) {
    posting_book_pub *row = &posting_book_search_pubs[slot];
    memset(row, 0, sizeof *row);
    memcpy(row->pub_id, ident, POSTING_BOOK_ID_BYTES);
    memcpy(row->post_id, post_ident, POSTING_BOOK_ID_BYTES);
    row->used = 1;
    posting_book_search_touched_pubs[posting_book_search_touched_pub_count] = slot;
    posting_book_search_touched_pub_count += 1u;
}

static uint32_t posting_book_search_old_find_post(const uint8_t ident[POSTING_BOOK_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        if (posting_book_search_posts[slot].used != 0 &&
            memcmp(posting_book_search_posts[slot].post_id, ident, POSTING_BOOK_ID_BYTES) == 0) {
            return slot;
        }
    }
    return UINT32_MAX;
}

static uint32_t posting_book_search_old_find_pub(const uint8_t ident[POSTING_BOOK_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        if (posting_book_search_pubs[slot].used != 0 &&
            memcmp(posting_book_search_pubs[slot].pub_id, ident, POSTING_BOOK_ID_BYTES) == 0) {
            return slot;
        }
    }
    return UINT32_MAX;
}

static uint32_t posting_book_search_count_post(const uint8_t ident[POSTING_BOOK_ID_BYTES]) {
    uint32_t matches = 0;
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        if (posting_book_search_posts[slot].used != 0 &&
            memcmp(posting_book_search_posts[slot].post_id, ident, POSTING_BOOK_ID_BYTES) == 0) {
            matches += 1u;
        }
    }
    return matches;
}

static uint32_t posting_book_search_count_pub_post(const uint8_t ident[POSTING_BOOK_ID_BYTES]) {
    uint32_t matches = 0;
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &posting_book_search_pubs[slot];
        if (pub->used != 0 && memcmp(pub->post_id, ident, POSTING_BOOK_ID_BYTES) == 0) matches += 1u;
    }
    return matches;
}

static uint32_t posting_book_search_count_bits(uint32_t mask) {
    uint32_t bits = 0;
    for (uint32_t bit = 0; bit < SEARCH_CANDIDATES; bit++) bits += (mask >> bit) & 1u;
    return bits;
}

static void t_search_first_place_wins_with_prefix_and_duplicates(ctest_t *test) {
    uint8_t first[POSTING_BOOK_ID_BYTES];
    uint8_t other[POSTING_BOOK_ID_BYTES];
    uint8_t missing[POSTING_BOOK_ID_BYTES];
    posting_book_search_clear_posts();
    posting_book_search_clear_pubs();
    posting_book_search_make_id(first, SEARCH_PREFIX_HEAD, 11);
    posting_book_search_make_id(other, SEARCH_PREFIX_HEAD, 12);
    posting_book_search_make_id(missing, SEARCH_PREFIX_HEAD, 13);
    posting_book_search_put_post(13, first);
    posting_book_search_put_post(70, other);
    posting_book_search_put_post(900, first);
    posting_book_search_put_post(1500, first);
    CHECK_EQ_U64(test, posting_book_search_count_post(first), 3u);
    CHECK_EQ_U64(test, posting_book_find_post(posting_book_search_posts, first), 13u);
    CHECK_EQ_U64(test, posting_book_search_old_find_post(first), 13u);
    CHECK_EQ_U64(test, posting_book_find_post(posting_book_search_posts, other), 70u);
    CHECK_EQ_U64(test, posting_book_find_post(posting_book_search_posts, missing), UINT32_MAX);
    posting_book_search_put_pub(21, first, other);
    posting_book_search_put_pub(900, other, first);
    posting_book_search_put_pub(1700, first, first);
    CHECK_EQ_U64(test, posting_book_find_pub(posting_book_search_pubs, first), 21u);
    CHECK_EQ_U64(test, posting_book_search_old_find_pub(first), 21u);
    CHECK_EQ_U64(test, posting_book_find_pub(posting_book_search_pubs, other), 900u);
    CHECK_EQ_U64(test, posting_book_find_pub(posting_book_search_pubs, missing), UINT32_MAX);
}

static void posting_book_search_isolated_prefixes(ctest_t *test) {
    uint8_t wanted[POSTING_BOOK_ID_BYTES];
    uint8_t near[POSTING_BOOK_ID_BYTES];
    posting_book_send send;
    posting_book_search_clear_posts();
    posting_book_search_clear_pubs();
    posting_book_search_make_id(wanted, SEARCH_PREFIX_HEAD, 21);
    posting_book_search_make_id(near, SEARCH_PREFIX_HEAD, 22);
    posting_book_search_put_post(5, near);
    posting_book_search_put_pub(7, near, near);
    posting_book_search_pubs[7].state = POSTING_BOOK_PUB_LIVE;
    posting_book_search_pubs[7].mode = POSTING_BOOK_MODE_API;
    posting_book_search_pubs[7].is_answered = 1;
    posting_book_search_pubs[7].sent.is_under_way = 1;
    posting_book_search_pubs[7].sent.has_left = 1;
    send = (posting_book_send){.post_id = wanted, .revision = 2, .with_answer = 1};
    CHECK_EQ_U64(test, posting_book_find_post(posting_book_search_posts, wanted), UINT32_MAX);
    CHECK_EQ_U64(test, posting_book_find_pub(posting_book_search_pubs, wanted), UINT32_MAX);
    CHECK(test, posting_book_other_send(posting_book_search_pubs, &send) == NULL);
    CHECK(test, !posting_book_is_being_sent(posting_book_search_pubs, wanted, 0u));
    CHECK(test, posting_book_online(posting_book_search_pubs, wanted) == NULL);
}

static void posting_book_search_setup_other(uint8_t wanted[POSTING_BOOK_ID_BYTES],
                                            uint8_t near[POSTING_BOOK_ID_BYTES]) {
    posting_book_search_clear_posts();
    posting_book_search_clear_pubs();
    posting_book_search_make_id(wanted, SEARCH_PREFIX_HEAD, 31);
    posting_book_search_make_id(near, SEARCH_PREFIX_HEAD, 32);
    posting_book_search_put_pub(10, wanted, wanted);
    posting_book_search_put_pub(20, wanted, wanted);
    posting_book_search_put_pub(30, wanted, wanted);
    posting_book_search_put_pub(50, near, near);
    posting_book_search_pubs[10].state = POSTING_BOOK_PUB_LIVE;
    posting_book_search_pubs[10].mode = POSTING_BOOK_MODE_API;
    posting_book_search_pubs[10].revision = 1u;
    posting_book_search_pubs[20].state = POSTING_BOOK_PUB_LIVE;
    posting_book_search_pubs[20].mode = POSTING_BOOK_MODE_API;
    posting_book_search_pubs[20].revision = 3u;
    posting_book_search_pubs[30].state = POSTING_BOOK_PUB_IN_FLIGHT;
    posting_book_search_pubs[30].mode = POSTING_BOOK_MODE_API;
    posting_book_search_pubs[30].due_utc = 1000;
    posting_book_search_pubs[30].is_answered = 1;
    posting_book_search_pubs[30].sent.has_left = 1;
    posting_book_search_pubs[30].revision = 1u;
    posting_book_search_pubs[50].state = POSTING_BOOK_PUB_LIVE;
    posting_book_search_pubs[50].mode = POSTING_BOOK_MODE_API;
    posting_book_search_pubs[50].revision = 9u;
}

static void t_search_other_searches_pin_hits(ctest_t *test) {
    uint8_t wanted[POSTING_BOOK_ID_BYTES];
    uint8_t near[POSTING_BOOK_ID_BYTES];
    posting_book_send send;
    const posting_book_pub *online;
    posting_book_search_setup_other(wanted, near);
    (void)near;
    CHECK_EQ_U64(test, posting_book_search_count_pub_post(wanted), 3u);
    online = posting_book_online(posting_book_search_pubs, wanted);
    CHECK(test, online == &posting_book_search_pubs[20]);
    CHECK(test, online == posting_book_search_old_online(wanted));
    CHECK(test, posting_book_is_being_sent(posting_book_search_pubs, wanted, 0u));
    CHECK(test, posting_book_search_old_being_sent(wanted, 0u));
    send = (posting_book_send){.post_id = wanted, .revision = 2u, .with_answer = 1u};
    CHECK(test, posting_book_other_send(posting_book_search_pubs, &send) == posting_book_search_pubs[30].pub_id);
    CHECK(test, posting_book_search_old_other_send(&send) == posting_book_search_pubs[30].pub_id);
}

static uint64_t posting_book_search_head(uint64_t seed, uint32_t book) {
    return ((uint64_t)SEARCH_PREFIX_HEAD << 32) ^ (seed << 20) ^ book;
}

static uint32_t posting_book_search_random_posts(uint64_t seed, uint32_t book) {
    uint32_t present = 0;
    uint32_t used = book + 1u;
    uint64_t state = seed * 1000u + book;
    if (book == SEARCH_BOOKS - 1u) used = POSTING_BOOK_POSTS;
    for (uint32_t step = 0; step < used; step++) {
        uint8_t ident[POSTING_BOOK_ID_BYTES];
        size_t slot;
        uint32_t body;
        state = posting_book_search_next(&state);
        slot = book == SEARCH_BOOKS - 1u ? step : state % POSTING_BOOK_POSTS;
        state = posting_book_search_next(&state);
        body = book == SEARCH_BOOKS - 1u ? step % SEARCH_CANDIDATES : posting_book_search_low32(state) % SEARCH_CANDIDATES;
        if (posting_book_search_posts[slot].used != 0) continue;
        posting_book_search_make_id(ident, posting_book_search_head(seed, book), body);
        posting_book_search_put_post(slot, ident);
        present |= 1u << body;
    }
    return present;
}

static uint32_t posting_book_search_check_posts(ctest_t *test, uint64_t seed, uint32_t book, uint32_t present) {
    uint32_t hits = 0;
    for (uint32_t body = 0; body < SEARCH_CANDIDATES + 10u; body++) {
        uint8_t ident[POSTING_BOOK_ID_BYTES];
        uint32_t result;
        uint32_t old_result;
        posting_book_search_make_id(ident, posting_book_search_head(seed, book), body);
        result = posting_book_find_post(posting_book_search_posts, ident);
        old_result = posting_book_search_old_find_post(ident);
        CHECK_EQ_U64(test, result, old_result);
        if (body < SEARCH_CANDIDATES && (present & (1u << body)) != 0) {
            CHECK(test, result < POSTING_BOOK_POSTS);
            hits += 1u;
        } else {
            CHECK_EQ_U64(test, result, UINT32_MAX);
        }
    }
    return hits;
}

static void t_search_random_posts_match_old_loop(ctest_t *test) {
    for (uint64_t seed = 1; seed <= SEARCH_SEEDS; seed++) {
        for (uint32_t book = 0; book < SEARCH_BOOKS; book++) {
            uint32_t present;
            posting_book_search_clear_posts();
            present = posting_book_search_random_posts(seed, book);
            CHECK_EQ_U64(test, posting_book_search_check_posts(test, seed, book, present),
                         posting_book_search_count_bits(present));
        }
    }
}

static uint32_t posting_book_search_random_pubs(uint64_t seed, uint32_t book) {
    uint32_t present = 0;
    uint32_t used = book % 17u + 1u;
    uint64_t state = seed * 2000u + book;
    if (book == SEARCH_BOOKS - 1u) used = POSTING_BOOK_PUBS;
    for (uint32_t step = 0; step < used; step++) {
        uint8_t ident[POSTING_BOOK_ID_BYTES];
        size_t slot;
        uint32_t body;
        state = posting_book_search_next(&state);
        slot = book == SEARCH_BOOKS - 1u ? step : state % POSTING_BOOK_PUBS;
        state = posting_book_search_next(&state);
        body = book == SEARCH_BOOKS - 1u ? step % SEARCH_CANDIDATES : posting_book_search_low32(state) % SEARCH_CANDIDATES;
        if (posting_book_search_pubs[slot].used != 0) continue;
        posting_book_search_make_id(ident, posting_book_search_head(seed, book), body);
        posting_book_search_put_pub(slot, ident, ident);
        present |= 1u << body;
    }
    return present;
}

static uint32_t posting_book_search_check_pubs(ctest_t *test, uint64_t seed, uint32_t book, uint32_t present) {
    uint32_t hits = 0;
    for (uint32_t body = 0; body < SEARCH_CANDIDATES + 10u; body++) {
        uint8_t ident[POSTING_BOOK_ID_BYTES];
        uint32_t result;
        uint32_t old_result;
        posting_book_search_make_id(ident, posting_book_search_head(seed, book), body);
        result = posting_book_find_pub(posting_book_search_pubs, ident);
        old_result = posting_book_search_old_find_pub(ident);
        CHECK_EQ_U64(test, result, old_result);
        if (body < SEARCH_CANDIDATES && (present & (1u << body)) != 0) {
            CHECK(test, result < POSTING_BOOK_PUBS);
            hits += 1u;
        } else {
            CHECK_EQ_U64(test, result, UINT32_MAX);
        }
    }
    return hits;
}

static void t_search_random_pubs_match_old_loop(ctest_t *test) {
    for (uint64_t seed = 1; seed <= SEARCH_SEEDS; seed++) {
        for (uint32_t book = 0; book < SEARCH_BOOKS; book++) {
            uint32_t present;
            posting_book_search_clear_pubs();
            present = posting_book_search_random_pubs(seed, book);
            CHECK_EQ_U64(test, posting_book_search_check_pubs(test, seed, book, present),
                         posting_book_search_count_bits(present));
        }
    }
}

static bool posting_book_search_old_is_open(const posting_book_pub *pub) {
    return pub->state == POSTING_BOOK_PUB_DUE || pub->state == POSTING_BOOK_PUB_IN_FLIGHT;
}

static const posting_book_pub *posting_book_search_old_online(const uint8_t *ident) {
    const posting_book_pub *newest = NULL;
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &posting_book_search_pubs[slot];
        if (pub->used == 0 || pub->state != POSTING_BOOK_PUB_LIVE || pub->is_closed != 0) continue;
        if (memcmp(pub->post_id, ident, POSTING_BOOK_ID_BYTES) != 0) continue;
        if (newest != NULL && newest->revision >= pub->revision) continue;
        newest = pub;
    }
    return newest;
}

static bool posting_book_search_old_being_sent(const uint8_t *ident, uint32_t own_revision) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &posting_book_search_pubs[slot];
        if (pub->used == 0 || pub->mode != POSTING_BOOK_MODE_API || pub->sent.withdrawn_for != 0) continue;
        if (pub->revision == own_revision || pub->sent.has_left == 0 || !posting_book_search_old_is_open(pub)) continue;
        if (memcmp(pub->post_id, ident, POSTING_BOOK_ID_BYTES) == 0) return true;
    }
    return false;
}

static const uint8_t *posting_book_search_old_other_send(const posting_book_send *send) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &posting_book_search_pubs[slot];
        if (!posting_book_is_unclear(pub, send->with_answer != 0) || pub->revision == send->revision) continue;
        if (memcmp(pub->post_id, send->post_id, POSTING_BOOK_ID_BYTES) == 0) return pub->pub_id;
    }
    return NULL;
}

static void posting_book_search_fill_random_pubs(uint64_t seed, uint32_t book) {
    uint64_t state = seed * 3000u + book;
    for (uint32_t step = 0; step < posting_book_search_touched_pub_count; step++) {
        size_t slot = posting_book_search_touched_pubs[step];
        posting_book_pub *pub = &posting_book_search_pubs[slot];
        uint8_t post_ident[POSTING_BOOK_ID_BYTES];
        uint32_t body = step % SEARCH_CANDIDATES;
        posting_book_search_make_id(post_ident, posting_book_search_head(seed, book), body);
        memcpy(pub->post_id, post_ident, POSTING_BOOK_ID_BYTES);
        state = posting_book_search_next(&state);
        pub->state = posting_book_search_low8(state % 6u + 1u);
        pub->is_closed = posting_book_search_low8((state >> 8) & 1u);
        pub->mode = ((state >> 9) & 1u) != 0 ? POSTING_BOOK_MODE_API : POSTING_BOOK_MODE_DESK;
        pub->revision = posting_book_search_low32(state >> 16) % 5u + 1u;
        pub->due_utc = ((state >> 24) & 1u) != 0 ? 1000 : 0;
        pub->is_answered = posting_book_search_low8((state >> 25) & 1u);
        pub->sent.withdrawn_for = ((state >> 26) & 1u) != 0 ? 1u : 0u;
        pub->sent.has_left = posting_book_search_low8((state >> 27) & 1u);
        pub->sent.is_under_way = posting_book_search_low8((state >> 28) & 1u);
    }
    if (posting_book_search_touched_pub_count > 0) {
        posting_book_pub *first = &posting_book_search_pubs[posting_book_search_touched_pubs[0]];
        first->state = POSTING_BOOK_PUB_LIVE;
        first->is_closed = 0;
        first->mode = POSTING_BOOK_MODE_API;
        first->sent.has_left = 1;
        first->is_answered = 1;
        first->sent.withdrawn_for = 0;
    }
}

static void posting_book_search_check_other(ctest_t *test, uint64_t seed, uint32_t book) {
    for (uint32_t body = 0; body < SEARCH_CANDIDATES + 10u; body++) {
        uint8_t ident[POSTING_BOOK_ID_BYTES];
        posting_book_send send;
        const posting_book_pub *online_new;
        const posting_book_pub *online_old;
        const uint8_t *send_new;
        const uint8_t *send_old;
        posting_book_search_make_id(ident, posting_book_search_head(seed, book), body);
        send = (posting_book_send){.post_id = ident, .revision = body % 5u + 1u,
                                    .with_answer = posting_book_search_low8(body & 1u)};
        online_new = posting_book_online(posting_book_search_pubs, ident);
        online_old = posting_book_search_old_online(ident);
        send_new = posting_book_other_send(posting_book_search_pubs, &send);
        send_old = posting_book_search_old_other_send(&send);
        CHECK(test, online_new == online_old);
        CHECK(test, send_new == send_old);
        CHECK_EQ_U64(test, posting_book_is_being_sent(posting_book_search_pubs, ident, 0u),
                     posting_book_search_old_being_sent(ident, 0u));
    }
}

static void posting_book_search_one_other(ctest_t *test, uint64_t seed, uint32_t book) {
    posting_book_search_clear_pubs();
    (void)posting_book_search_random_pubs(seed, book);
    posting_book_search_fill_random_pubs(seed, book);
    posting_book_search_check_other(test, seed, book);
}

static void t_search_random_other_searches_match_old_loops(ctest_t *test) {
    for (uint64_t seed = 1; seed <= SEARCH_SEEDS; seed++) {
        for (uint32_t book = 0; book < SEARCH_BOOKS; book++) posting_book_search_one_other(test, seed, book);
    }
}

CTEST_SUITE("posting_book_search",
            {"first_place_wins_with_prefix_and_duplicates", t_search_first_place_wins_with_prefix_and_duplicates},
            {"isolated_prefixes_do_not_match", posting_book_search_isolated_prefixes},
            {"other_searches_pin_hits", t_search_other_searches_pin_hits},
            {"random_posts_match_old_loop", t_search_random_posts_match_old_loop},
            {"random_pubs_match_old_loop", t_search_random_pubs_match_old_loop},
            {"random_other_searches_match_old_loops", t_search_random_other_searches_match_old_loops})
