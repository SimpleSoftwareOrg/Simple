#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum {
    COUNT_WAITING_PAGE = 17,
    COUNT_WAITING_TURNS_MAX = 32,
    COUNT_WAITING_DROPS = 6
};

typedef struct posting_view_count_waiting_expect {
    uint32_t states;
    uint32_t zero;
    uint32_t small;
    uint32_t many;
    uint32_t doubles;
    uint32_t left;
} posting_view_count_waiting_expect;

typedef struct posting_view_count_waiting_tally {
    uint32_t states;
    uint32_t zero;
    uint32_t small;
    uint32_t many;
    uint32_t doubles;
    uint32_t left;
} posting_view_count_waiting_tally;

typedef struct posting_view_count_waiting_seed {
    bool has_double;
    bool has_left;
    uint8_t reserved[2];
    uint32_t posts;
} posting_view_count_waiting_seed;

static posting_view_bench count_waiting_bench;
static posting_setup_state count_waiting_owners;
static posting_view_scratch count_waiting_scratch;
static posting_view_facts count_waiting_facts;
static posting_sheets_viewer count_waiting_viewer_state;
static unsigned char count_waiting_place[ROWS_TAIL_MAX];
static char count_waiting_digits[ROWS_DIGITS_BYTES];
static char count_waiting_id[EDITORIAL_ID_BYTES * 2 + 1];

static posting_view_facts posting_view_count_waiting_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .owners = &count_waiting_owners,
                                .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static posting_sheets_viewer posting_view_count_waiting_viewer(const posting_view_facts *facts) {
    return (posting_sheets_viewer){.names = facts->drafting,
                                   .goes = {.content = facts->content,
                                            .held = {.alerts = facts->alerts, .follow = facts->follow,
                                                     .channels = facts->pubs->channels, .now_utc = facts->now_utc}}};
}

static uint32_t posting_view_count_waiting_next(uint32_t *random) {
    uint32_t value = *random;
    value ^= value << 13u;
    value ^= value >> 17u;
    value ^= value << 5u;
    *random = value;
    return value;
}

static uint32_t posting_view_count_waiting_below(uint32_t *random, uint32_t limit) {
    uint32_t value = posting_view_count_waiting_next(random);
    if (limit == 0u) return 0u;
    return value % limit;
}

static uint32_t posting_view_count_waiting_post_count(uint32_t *random) {
    uint32_t band = posting_view_count_waiting_below(random, 3u);
    if (band == 0u) return 0u;
    if (band == 1u) return posting_view_count_waiting_below(random, 5u) + 1u;
    return posting_view_count_waiting_below(random, 61u);
}

static void posting_view_count_waiting_seed_left(uint32_t *random, uint32_t left_count) {
    static const uint8_t states[2] = {EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_POST_REJECTED_STATE};
    for (uint32_t slot = 0u; slot < left_count; slot++) {
        posting_content_state *content = posting_view_bench_content();
        uint32_t number = 5000u + slot;
        uint8_t state = states[posting_view_count_waiting_below(random, 2u)];
        content->posts[slot] = (posting_content_post){.used = 1u, .channel = 1u, .state = state};
        posting_view_bench_id(content->posts[slot].post_id, 0x10u, number);
        content->pubs[slot] = (posting_content_pub){.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                                    .revision = 1u, .deletion = POSTING_BOOK_DELETION_NOT_POSSIBLE};
        posting_view_bench_id(content->pubs[slot].post_id, 0x10u, number);
        posting_view_bench_id(content->pubs[slot].pub_id, 0x30u, number);
    }
}

static void posting_view_count_waiting_seed_double(uint32_t *random, uint32_t post_count) {
    uint32_t target = posting_view_count_waiting_below(random, post_count) + 1u;
    publications_book *pubs;
    publications_record *rec;
    posting_view_wait_kit_pub(1000u, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_CHALLENGE);
    pubs = posting_view_bench_pubs();
    rec = &pubs->records[pubs->count - 1u];
    posting_view_bench_id(rec->post_id, 0x10u, target);
    posting_view_wait_kit_pub(1100u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    rec = &posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u];
    posting_view_bench_id(rec->post_id, 0x10u, target);
}

static void posting_view_count_waiting_seed_pub(uint32_t number, uint32_t pick) {
    static const uint8_t other_states[4] = {EDITORIAL_PUB_UNKNOWN_STATE, EDITORIAL_PUB_FAILED_STATE,
                                            EDITORIAL_PUB_DUE_STATE, EDITORIAL_PUB_IN_FLIGHT_STATE};
    static const uint8_t reasons[5] = {EDITORIAL_WAIT_CHALLENGE, EDITORIAL_WAIT_MANUAL, EDITORIAL_WAIT_DESK_CONTENT,
                                       EDITORIAL_WAIT_UNKNOWN, EDITORIAL_WAIT_AUTH_FAILED};
    uint32_t kind = pick % 4u;
    if (kind == 0u) return;
    if (kind == 1u) {
        posting_view_wait_kit_pub(number, 1u, EDITORIAL_PUB_WAITS_PERSON_STATE, reasons[(pick / 4u) % 5u]);
        return;
    }
    if (kind == 2u) {
        posting_view_wait_kit_pub(number, 1u, other_states[(pick / 4u) % 4u], 0u);
        return;
    }
    posting_view_wait_kit_pub(number, 1u, EDITORIAL_PUB_LIVE_STATE, 0u);
}

static void posting_view_count_waiting_seed_posts(uint32_t *random, uint32_t post_count, bool batch) {
    static const uint8_t states[6] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_STALE_STATE,
                                      EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_REJECTED_STATE,
                                      EDITORIAL_POST_WITHDRAWN_STATE};
    static const int64_t offsets[6] = {POSTING_VIEW_WAIT_KIT_DAY, 2 * POSTING_VIEW_WAIT_KIT_DAY,
                                       3 * POSTING_VIEW_WAIT_KIT_DAY, 5 * POSTING_VIEW_WAIT_KIT_DAY,
                                       9 * POSTING_VIEW_WAIT_KIT_DAY, -60};
    for (uint32_t index = 0u; index < post_count; index++) {
        bool held_post = batch && index < 2u;
        uint8_t state = states[(posting_view_count_waiting_below(random, 6u) + index) % 6u];
        int64_t start = offsets[posting_view_count_waiting_below(random, 6u)];
        if (batch && index == 0u) state = EDITORIAL_POST_APPROVED_STATE;
        if (batch && index == 1u) state = EDITORIAL_POST_DRAFT;
        if (held_post) start = 2 * POSTING_VIEW_WAIT_KIT_DAY;
        posting_view_wait_kit_post(index + 1u, 1u, state, start);
        if (!held_post) posting_view_count_waiting_seed_pub(index + 1u, posting_view_count_waiting_below(random, 20u));
    }
}

static bool posting_view_count_waiting_seed_state(uint32_t *random, posting_view_count_waiting_seed *seed) {
    uint32_t post_count = posting_view_count_waiting_post_count(random);
    bool batch = posting_view_count_waiting_below(random, 2u) != 0u;
    uint32_t left_count = posting_view_count_waiting_below(random, 4u);
    bool double_flag = posting_view_count_waiting_below(random, 2u) != 0u && post_count > 0u;
    if (!posting_view_wait_kit_open(&count_waiting_bench)) return false;
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    if (batch && rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u) != RULES_OK) return false;
    posting_view_count_waiting_seed_posts(random, post_count, batch);
    if (double_flag) posting_view_count_waiting_seed_double(random, post_count);
    posting_view_count_waiting_seed_left(random, left_count);
    *seed = (posting_view_count_waiting_seed){.has_double = double_flag, .has_left = left_count > 0u, .posts = post_count};
    return true;
}

static void posting_view_count_waiting_drop_first(posting_view_facts *facts, uint32_t slot) {
    if (slot == 0u) facts->posts = NULL;
    else if (slot == 1u) facts->pubs = NULL;
    else if (slot == 2u) facts->drafting = NULL;
    else if (slot == 3u) facts->alerts = NULL;
    else if (slot == 4u) facts->marks = NULL;
    else facts->content = NULL;
}

static void posting_view_count_waiting_drop_second(posting_view_facts *facts, uint32_t slot) {
    if (slot == 0u) facts->follow = NULL;
    else if (slot == 1u) facts->rules = NULL;
    else if (slot == 2u) facts->week_batch = NULL;
    else if (slot == 3u) facts->schedule = NULL;
    else if (slot == 4u) facts->messages = NULL;
    else facts->owners = NULL;
}

static void posting_view_count_waiting_expect_unknown(ctest_t *test, const posting_view_facts *facts,
                                                      const posting_sheets_viewer *viewer) {
    uint32_t count = 4242u;
    CHECK(test, !posting_view_count_waiting(facts, &count_waiting_scratch, viewer, &count));
    CHECK_EQ_U64(test, count, 4242u);
}

static uint64_t posting_view_count_waiting_read_page(ctest_t *test, const posting_sheets_viewer *viewer,
                                                     const core_str_t *after, uint32_t *rows_on_page) {
    const posting_view_sheet_ask ask = {.facts = &count_waiting_facts, .scratch = &count_waiting_scratch, .item = *after,
                                        .rows = COUNT_WAITING_PAGE, .list = POSTING_VIEW_LIST_WAITING};
    posting_sheets_page page = {.viewer = viewer, .place = count_waiting_place, .capacity = sizeof count_waiting_place};
    rows_data data;
    rows_place place = {0};
    uint64_t rest;
    uint32_t rows = 0u;
    CHECK(test, posting_view_collect_list(&ask, &page));
    CHECK(test, rows_data_open(&data, page.place, page.bytes, &posting_sheets_waiting_table));
    while (rows_data_next(&data, &place)) {
        core_str_t item_id = rows_data_text(&data, place, core_str_from_cstr("id"), count_waiting_digits);
        if (item_id.len == EDITORIAL_ID_BYTES * 2u) memcpy(count_waiting_id, item_id.ptr, EDITORIAL_ID_BYTES * 2u);
        rows += 1u;
    }
    rest = rows_data_rest(&data, (rows_place){0u, data.bytes}, POSTING_SHEETS_SHAPE_WAITING);
    *rows_on_page = rows;
    return rest;
}

static uint64_t posting_view_count_waiting_walk(ctest_t *test, const posting_sheets_viewer *viewer, uint64_t *head) {
    core_str_t after = {0};
    uint64_t first_total = 0u;
    uint32_t collected = 0u;
    for (uint32_t turn = 0u; turn < COUNT_WAITING_TURNS_MAX; turn++) {
        uint32_t on_page = 0u;
        uint64_t rest = posting_view_count_waiting_read_page(test, viewer, &after, &on_page);
        collected += on_page;
        if (turn == 0u) first_total = on_page + rest;
        if (rest == 0u) {
            CHECK_EQ_U64(test, collected, first_total);
            *head = first_total;
            return collected;
        }
        after = (core_str_t){count_waiting_id, EDITORIAL_ID_BYTES * 2u};
    }
    CHECK(test, false);
    return 0u;
}

static void posting_view_count_waiting_note(posting_view_count_waiting_tally *tally, uint64_t count,
                                            const posting_view_count_waiting_seed *seed) {
    tally->states += 1u;
    if (count == 0u) tally->zero += 1u;
    else if (count <= 5u) tally->small += 1u;
    else tally->many += 1u;
    if (seed->has_double) tally->doubles += 1u;
    if (seed->has_left) tally->left += 1u;
}

static void posting_view_count_waiting_check_state(ctest_t *test, const posting_view_count_waiting_seed *seed,
                                                   posting_view_count_waiting_tally *tally) {
    uint32_t count = 4242u;
    uint64_t head = 0u;
    uint64_t walked;
    count_waiting_facts = posting_view_count_waiting_facts();
    count_waiting_viewer_state = posting_view_count_waiting_viewer(&count_waiting_facts);
    CHECK(test, posting_view_count_waiting(&count_waiting_facts, &count_waiting_scratch, &count_waiting_viewer_state, &count));
    walked = posting_view_count_waiting_walk(test, &count_waiting_viewer_state, &head);
    CHECK_EQ_U64(test, count, head);
    CHECK_EQ_U64(test, walked, head);
    CHECK_EQ_U64(test, walked, count);
    posting_view_count_waiting_note(tally, head, seed);
}

static void posting_view_count_waiting_run_case(ctest_t *test, uint32_t seed,
                                                const posting_view_count_waiting_expect *expect) {
    posting_view_count_waiting_tally tally = {0};
    uint32_t random = seed;
    for (uint32_t turn = 0u; turn < expect->states; turn++) {
        posting_view_count_waiting_seed state_seed = {0};
        CHECK(test, posting_view_count_waiting_seed_state(&random, &state_seed));
        posting_view_count_waiting_check_state(test, &state_seed, &tally);
    }
    CHECK_EQ_U64(test, tally.states, expect->states);
    CHECK_EQ_U64(test, tally.zero, expect->zero);
    CHECK_EQ_U64(test, tally.small, expect->small);
    CHECK_EQ_U64(test, tally.many, expect->many);
    CHECK_EQ_U64(test, tally.doubles, expect->doubles);
    CHECK_EQ_U64(test, tally.left, expect->left);
}

static void posting_view_count_waiting_random_states_seed_one(ctest_t *test) {
    static const posting_view_count_waiting_expect expect = {.states = 20u, .zero = 1u, .small = 12u, .many = 7u,
                                                              .doubles = 11u, .left = 15u};
    posting_view_count_waiting_run_case(test, 2654435761u, &expect);
}

static void posting_view_count_waiting_random_states_seed_two(ctest_t *test) {
    static const posting_view_count_waiting_expect expect = {.states = 20u, .zero = 5u, .small = 11u, .many = 4u,
                                                              .doubles = 8u, .left = 13u};
    posting_view_count_waiting_run_case(test, 2246822519u, &expect);
}

static void posting_view_count_waiting_random_states_seed_three(ctest_t *test) {
    static const posting_view_count_waiting_expect expect = {.states = 20u, .zero = 1u, .small = 12u, .many = 7u,
                                                              .doubles = 8u, .left = 12u};
    posting_view_count_waiting_run_case(test, 3266489917u, &expect);
}

static void posting_view_count_waiting_missing_inputs_are_unknown(ctest_t *test) {
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    uint32_t count = 4242u;
    CHECK(test, posting_view_wait_kit_open(&count_waiting_bench));
    facts = posting_view_count_waiting_facts();
    viewer = posting_view_count_waiting_viewer(&facts);
    CHECK(test, !posting_view_count_waiting(NULL, &count_waiting_scratch, &viewer, &count));
    CHECK_EQ_U64(test, count, 4242u);
    CHECK(test, !posting_view_count_waiting(&facts, NULL, &viewer, &count));
    CHECK_EQ_U64(test, count, 4242u);
    CHECK(test, !posting_view_count_waiting(&facts, &count_waiting_scratch, NULL, &count));
    CHECK_EQ_U64(test, count, 4242u);
    CHECK(test, !posting_view_count_waiting(&facts, &count_waiting_scratch, &viewer, NULL));
    viewer.goes.content = NULL;
    CHECK(test, !posting_view_count_waiting(&facts, &count_waiting_scratch, &viewer, &count));
    CHECK_EQ_U64(test, count, 4242u);
}

static void posting_view_count_waiting_missing_facts_are_unknown(ctest_t *test) {
    posting_view_facts base;
    posting_sheets_viewer viewer;
    CHECK(test, posting_view_wait_kit_open(&count_waiting_bench));
    base = posting_view_count_waiting_facts();
    viewer = posting_view_count_waiting_viewer(&base);
    for (uint32_t slot = 0u; slot < COUNT_WAITING_DROPS; slot++) {
        posting_view_facts facts = base;
        posting_view_count_waiting_drop_first(&facts, slot);
        posting_view_count_waiting_expect_unknown(test, &facts, &viewer);
    }
    for (uint32_t slot = 0u; slot < COUNT_WAITING_DROPS; slot++) {
        posting_view_facts facts = base;
        posting_view_count_waiting_drop_second(&facts, slot);
        posting_view_count_waiting_expect_unknown(test, &facts, &viewer);
    }
}

static void posting_view_count_waiting_empty_book_counts_zero(ctest_t *test) {
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    uint32_t count = 4242u;
    CHECK(test, posting_view_wait_kit_open(&count_waiting_bench));
    facts = posting_view_count_waiting_facts();
    viewer = posting_view_count_waiting_viewer(&facts);
    CHECK(test, posting_view_count_waiting(&facts, &count_waiting_scratch, &viewer, &count));
    CHECK_EQ_U64(test, count, 0u);
}

static void posting_view_count_waiting_seed_full(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&count_waiting_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t number = 1u; number <= 2048u; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    }
    for (uint32_t number = 10000u; number <= 14095u; number++) {
        posting_view_wait_kit_pub(number, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    }
}

static void posting_view_count_waiting_full_book_counts_every_row(ctest_t *test) {
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    uint32_t count = 0u;
    posting_view_count_waiting_seed_full(test);
    facts = posting_view_count_waiting_facts();
    viewer = posting_view_count_waiting_viewer(&facts);
    CHECK(test, posting_view_count_waiting(&facts, &count_waiting_scratch, &viewer, &count));
    CHECK_EQ_U64(test, count, 6144u);
    posting_view_wait_kit_post(2049u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(14096u, 1u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    count = 0u;
    CHECK(test, posting_view_count_waiting(&facts, &count_waiting_scratch, &viewer, &count));
    CHECK_EQ_U64(test, count, 6144u);
}

CTEST_SUITE("posting_view_count_waiting",
            {"random_states_seed_one", posting_view_count_waiting_random_states_seed_one},
            {"random_states_seed_two", posting_view_count_waiting_random_states_seed_two},
            {"random_states_seed_three", posting_view_count_waiting_random_states_seed_three},
            {"missing_inputs_are_unknown", posting_view_count_waiting_missing_inputs_are_unknown},
            {"missing_facts_are_unknown", posting_view_count_waiting_missing_facts_are_unknown},
            {"empty_book_counts_zero", posting_view_count_waiting_empty_book_counts_zero},
            {"full_book_counts_every_row", posting_view_count_waiting_full_book_counts_every_row})
