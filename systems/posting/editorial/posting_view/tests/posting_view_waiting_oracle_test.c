#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum {
    ORACLE_STORES = 2000,
    ORACLE_PASS_PLACES = POSTS_CAP + PUBLICATIONS_CAP,
    ORACLE_KEY_CAP = POSTS_CAP + PUBLICATIONS_CAP,
    ORACLE_CURSORS = 5,
    ORACLE_CURSOR_NONE = 0,
    ORACLE_CURSOR_FIRST = 1,
    ORACLE_CURSOR_LAST = 2,
    ORACLE_CURSOR_MIDDLE = 3,
    ORACLE_CURSOR_UNKNOWN = 4
};

typedef struct oracle_capture {
    uint8_t item_ids[ROWS_PAGE_ROWS][EDITORIAL_ID_BYTES];
    uint32_t count;
    uint32_t offset;
    uint32_t total;
    uint32_t visits;
} oracle_capture;

typedef struct oracle_expect {
    uint8_t item_ids[ROWS_PAGE_ROWS][EDITORIAL_ID_BYTES];
    uint32_t count;
    uint32_t offset;
    uint32_t total;
} oracle_expect;

typedef struct oracle_query {
    const uint8_t *after;
    uint32_t pool_count;
    uint32_t total;
    uint32_t rows;
    uint8_t list;
    uint8_t reserved[3];
} oracle_query;

static posting_view_bench oracle_bench;
static posting_view_scratch oracle_scratch;
static posting_order_key oracle_pool[ORACLE_KEY_CAP];
static posting_order_key oracle_sorted[ORACLE_KEY_CAP];
static oracle_capture oracle_seen;
static oracle_expect oracle_expected;
static uint32_t oracle_prev_posts;
static uint32_t oracle_prev_pubs;
static bool oracle_prev_held;
static uint8_t oracle_unknown_id[EDITORIAL_ID_BYTES] = {0xEEu, 0xEEu, 0xEEu, 0xEEu};

static uint64_t posting_view_oracle_rand(uint64_t *state) {
    uint64_t value = *state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *state = value;
    return value;
}

static posting_view_facts posting_view_oracle_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static void posting_view_oracle_capture(const posting_page_wait_source *source, const void *user) {
    oracle_capture *out = *(oracle_capture *const *)user;
    out->visits += 1u;
    out->count = source->chosen_count <= ROWS_PAGE_ROWS ? source->chosen_count : ROWS_PAGE_ROWS;
    out->offset = (uint32_t)source->offset;
    out->total = (uint32_t)source->total;
    for (uint32_t slot = 0u; slot < out->count; slot++) {
        memcpy(out->item_ids[slot], source->chosen[slot].item_id, EDITORIAL_ID_BYTES);
    }
}

static uint32_t posting_view_oracle_gather_pool(const posting_view_facts *facts, const posting_view_order *order) {
    uint32_t count = 0u;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        posting_order_key cand = {.rank = order->post_rank[slot], .stamp = posting_view_wait_stamp(entry),
                                  .slot = slot, .kind = POSTING_VIEW_ROW_POST, .active = 1u};
        if (cand.rank == POSTING_ORDER_HIDDEN) continue;
        memcpy(cand.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        if (order->post_waits[slot] == POSTING_VIEW_GROUP_HELD) {
            cand.kind = POSTING_VIEW_ROW_HELD;
            if (!posting_view_facts_pub_id(entry, cand.item_id)) continue;
        }
        oracle_pool[count++] = cand;
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        posting_order_key cand = {.rank = order->pub_rank[slot], .stamp = rec->changed_us,
                                  .slot = slot, .kind = POSTING_VIEW_ROW_PUB, .active = 1u};
        if (cand.rank == POSTING_ORDER_HIDDEN) continue;
        memcpy(cand.item_id, rec->pub_id, EDITORIAL_ID_BYTES);
        oracle_pool[count++] = cand;
    }
    return count;
}

static bool posting_view_oracle_judge_next(uint32_t pool_count, posting_order_key *cursor) {
    posting_order_key best = {0};
    for (uint32_t slot = 0u; slot < pool_count; slot++) {
        posting_order_consider(&oracle_pool[slot], cursor, &best);
    }
    if (best.active == 0u) return false;
    *cursor = best;
    return true;
}

static uint32_t posting_view_oracle_judge_take(uint32_t pool_count, posting_order_key *cursor,
                                               uint32_t rows, oracle_expect *expect) {
    uint32_t count = 0u;
    while (count < rows && posting_view_oracle_judge_next(pool_count, cursor)) {
        memcpy(expect->item_ids[count], cursor->item_id, EDITORIAL_ID_BYTES);
        count += 1u;
    }
    return count;
}

static uint32_t posting_view_oracle_judge_skip(uint32_t pool_count, const uint8_t *after, posting_order_key *cursor) {
    uint32_t before = 0u;
    while (after != NULL && posting_view_oracle_judge_next(pool_count, cursor)) {
        before += 1u;
        if (memcmp(cursor->item_id, after, EDITORIAL_ID_BYTES) == 0) return before;
    }
    *cursor = (posting_order_key){0};
    return 0u;
}

static uint32_t posting_view_oracle_sort_all(uint32_t pool_count) {
    posting_order_key cursor = {0};
    uint32_t sorted_count = 0u;
    while (posting_view_oracle_judge_next(pool_count, &cursor)) {
        oracle_sorted[sorted_count++] = cursor;
    }
    return sorted_count;
}

static uint32_t posting_view_oracle_listed_count(const posting_view_order *order) {
    uint32_t count = 0u;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        if (order->post_rank[slot] != POSTING_ORDER_HIDDEN) count += 1u;
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        if (order->pub_rank[slot] != POSTING_ORDER_HIDDEN) count += 1u;
    }
    return count;
}

static void posting_view_oracle_judge_run(const oracle_query *query, oracle_expect *expect) {
    posting_order_key cursor = {0};
    memset(expect, 0, sizeof *expect);
    expect->total = query->total;
    expect->offset = posting_view_oracle_judge_skip(query->pool_count, query->after, &cursor);
    if (expect->offset >= query->total) {
        cursor = (posting_order_key){0};
        expect->offset = 0u;
    }
    expect->count = posting_view_oracle_judge_take(query->pool_count, &cursor, query->rows, expect);
}

static void posting_view_oracle_expect_from_sorted(const oracle_query *query, oracle_expect *expect) {
    uint32_t start = 0u;
    memset(expect, 0, sizeof *expect);
    expect->total = query->total;
    if (query->after != NULL) {
        for (uint32_t slot = 0u; slot < query->pool_count; slot++) {
            if (memcmp(oracle_sorted[slot].item_id, query->after, EDITORIAL_ID_BYTES) == 0) {
                start = slot + 1u;
                break;
            }
        }
    }
    if (start >= query->total) start = 0u;
    expect->offset = start;
    while (expect->count < query->rows && start + expect->count < query->pool_count) {
        memcpy(expect->item_ids[expect->count], oracle_sorted[start + expect->count].item_id, EDITORIAL_ID_BYTES);
        expect->count += 1u;
    }
}

static void posting_view_oracle_seed_post(uint32_t number, uint64_t draw) {
    static const uint8_t states[5] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_APPROVED_STATE,
                                      EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_WITHDRAWN_STATE};
    int64_t day_shift = (draw % 5u == 0u) ? -10 : (int64_t)(draw % 4u);
    int64_t stamp_shift = (int64_t)((draw >> 8) % 3u);
    posting_view_bench_post_spec spec = {.num = number, .channel = 1u, .state = states[(draw >> 16) % 5u],
                                         .text = "Body", .stamp_us = POSTING_VIEW_BENCH_BASE_US + stamp_shift,
                                         .event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + day_shift * POSTING_VIEW_WAIT_KIT_DAY};
    posting_view_bench_seed_post(&spec);
    if (spec.state == EDITORIAL_POST_SCHEDULED_STATE) {
        posting_view_bench_posts()->entries[number - 1u].due_utc = POSTING_VIEW_WAIT_KIT_NOW + (day_shift + 1) * 3600;
    }
}

static void posting_view_oracle_seed_pub(uint32_t number, uint64_t draw) {
    static const uint8_t states[4] = {EDITORIAL_PUB_FAILED_STATE, EDITORIAL_PUB_UNKNOWN_STATE,
                                      EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_PUB_LIVE_STATE};
    posting_view_bench_pub_spec spec = {.num = number, .channel = 1u, .state = states[(draw >> 20) % 4u],
                                        .reason = 1u, .stamp_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)((draw >> 24) % 3u),
                                        .url = "https://post.example.test/1"};
    posting_view_bench_seed_pub(&spec);
}

static void posting_view_oracle_clear_store(bool with_held) {
    posts_state *posts = posting_view_bench_posts();
    publications_book *pubs = posting_view_bench_pubs();
    if (oracle_prev_held || with_held) {
        posting_view_bench_reset_facts(&oracle_bench);
        posting_view_wait_kit_channel(1u, "news", 1u, 0u);
        oracle_prev_posts = 0u;
        oracle_prev_pubs = 0u;
        oracle_prev_held = with_held;
        return;
    }
    if (oracle_prev_posts > 0u) memset(posts->entries, 0, (size_t)oracle_prev_posts * sizeof posts->entries[0]);
    if (oracle_prev_pubs > 0u) memset(pubs->records, 0, (size_t)oracle_prev_pubs * sizeof pubs->records[0]);
    posts->count = 0u;
    pubs->count = 0u;
}

static void posting_view_oracle_seed_store(uint32_t post_count, uint64_t *seed, bool with_held) {
    posting_view_oracle_clear_store(with_held);
    if (with_held) {
        posting_view_wait_kit_seed_plan(POSTING_VIEW_WAIT_KIT_PLAN_HELD);
        oracle_prev_posts = posting_view_bench_posts()->count;
        oracle_prev_pubs = posting_view_bench_pubs()->count;
        return;
    }
    for (uint32_t number = 1u; number <= post_count; number++) {
        uint64_t draw = posting_view_oracle_rand(seed);
        posting_view_oracle_seed_post(number, draw);
        if ((draw & 3u) == 0u) posting_view_oracle_seed_pub(number, draw);
    }
    oracle_prev_posts = posting_view_bench_posts()->count;
    oracle_prev_pubs = posting_view_bench_pubs()->count;
}

static const uint8_t *posting_view_oracle_cursor_id(uint32_t kind, uint32_t sorted_count) {
    if (kind == ORACLE_CURSOR_NONE || sorted_count == 0u) return NULL;
    if (kind == ORACLE_CURSOR_FIRST) return oracle_sorted[0].item_id;
    if (kind == ORACLE_CURSOR_LAST) return oracle_sorted[sorted_count - 1u].item_id;
    if (kind == ORACLE_CURSOR_MIDDLE) return oracle_sorted[sorted_count / 2u].item_id;
    return oracle_unknown_id;
}

static void posting_view_oracle_check_call(ctest_t *test, const posting_view_facts *facts,
                                           const oracle_query *query, const oracle_expect *expect) {
    oracle_capture *out = &oracle_seen;
    posting_view_waiting_ask ask = {.after = query->after, .visit = posting_view_oracle_capture,
                                    .user = &out, .rows = query->rows, .list = query->list};
    memset(&oracle_seen, 0, sizeof oracle_seen);
    oracle_scratch.order.looked_at = 0u;
    posting_view_visit_waiting(facts, &oracle_scratch, &ask);
    CHECK_EQ_U64(test, oracle_seen.visits, 1u);
    CHECK_EQ_U64(test, oracle_seen.total, expect->total);
    CHECK_EQ_U64(test, oracle_seen.offset, expect->offset);
    CHECK_EQ_U64(test, oracle_seen.count, expect->count);
    if (query->after == NULL) CHECK_EQ_U64(test, oracle_scratch.order.looked_at, ORACLE_PASS_PLACES);
    else CHECK(test, oracle_scratch.order.looked_at <= 2u * ORACLE_PASS_PLACES);
    for (uint32_t slot = 0u; slot < expect->count; slot++) {
        CHECK_EQ_MEM(test, oracle_seen.item_ids[slot], EDITORIAL_ID_BYTES, expect->item_ids[slot], EDITORIAL_ID_BYTES);
    }
}

static uint32_t posting_view_oracle_store_size(uint32_t store, uint64_t *seed) {
    static const uint32_t edge_sizes[10] = {0u, 1u, 2u, 3u, 39u, 40u, 41u, 42u, 81u, POSTS_CAP};
    if (store < 10u) return edge_sizes[store];
    if (store % 250u == 0u) return POSTS_CAP;
    return (uint32_t)(posting_view_oracle_rand(seed) % 64u);
}

static void posting_view_oracle_prime(const posting_view_facts *facts, uint8_t list) {
    oracle_capture *out = &oracle_seen;
    posting_view_waiting_ask ask = {.visit = posting_view_oracle_capture, .user = &out, .rows = 1u, .list = list};
    memset(&oracle_seen, 0, sizeof oracle_seen);
    posting_view_visit_waiting(facts, &oracle_scratch, &ask);
}

static void posting_view_oracle_check_large(ctest_t *test, const posting_view_facts *facts, oracle_query *query) {
    const uint8_t *cursors[ORACLE_CURSORS] = {NULL, NULL, NULL, NULL, oracle_unknown_id};
    query->rows = (query->total % ROWS_PAGE_ROWS) + 1u;
    if (query->pool_count > 0u) {
        cursors[ORACLE_CURSOR_FIRST] = oracle_pool[0].item_id;
        cursors[ORACLE_CURSOR_MIDDLE] = oracle_pool[query->pool_count / 2u].item_id;
        cursors[ORACLE_CURSOR_LAST] = oracle_pool[query->pool_count - 1u].item_id;
    }
    for (uint32_t kind = 0u; kind < ORACLE_CURSORS; kind++) {
        query->after = cursors[kind];
        posting_view_oracle_judge_run(query, &oracle_expected);
        posting_view_oracle_check_call(test, facts, query, &oracle_expected);
    }
}

static void posting_view_oracle_check_store(ctest_t *test, uint32_t store, uint64_t *seed) {
    posting_view_facts facts = posting_view_oracle_facts();
    uint32_t post_count = posting_view_oracle_store_size(store, seed);
    bool with_held = (store % 50u == 11u);
    oracle_query query = {.list = with_held ? (uint8_t)POSTING_VIEW_LIST_WAITING : (uint8_t)(store % 3u),
                          .rows = (store % ROWS_PAGE_ROWS) + 1u};
    posting_view_oracle_seed_store(post_count, seed, with_held);
    facts.order = &oracle_scratch.order;
    posting_view_oracle_prime(&facts, query.list);
    query.pool_count = posting_view_oracle_gather_pool(&facts, &oracle_scratch.order);
    query.total = posting_view_oracle_listed_count(&oracle_scratch.order);
    if (post_count > 82u) {
        posting_view_oracle_check_large(test, &facts, &query);
        return;
    }
    query.pool_count = posting_view_oracle_sort_all(query.pool_count);
    for (uint32_t cursor_kind = 0u; cursor_kind < ORACLE_CURSORS; cursor_kind++) {
        query.after = posting_view_oracle_cursor_id(cursor_kind, query.pool_count);
        posting_view_oracle_expect_from_sorted(&query, &oracle_expected);
        posting_view_oracle_check_call(test, &facts, &query, &oracle_expected);
    }
}

static void posting_view_oracle_run_range(ctest_t *test, uint32_t begin, uint32_t end) {
    CHECK(test, posting_view_wait_kit_open(&oracle_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    oracle_prev_posts = 0u;
    oracle_prev_pubs = 0u;
    oracle_prev_held = false;
    for (uint32_t store = begin; store < end; store++) {
        uint64_t seed = 0x51a7b3c9d2e4f601ull ^ ((uint64_t)(store + 1u) * 0x9e3779b97f4a7c15ull);
        posting_view_oracle_check_store(test, store, &seed);
    }
}

static void posting_view_oracle_stores_0_to_249(ctest_t *test) { posting_view_oracle_run_range(test, 0u, 250u); }
static void posting_view_oracle_stores_250_to_499(ctest_t *test) { posting_view_oracle_run_range(test, 250u, 500u); }
static void posting_view_oracle_stores_500_to_749(ctest_t *test) { posting_view_oracle_run_range(test, 500u, 750u); }
static void posting_view_oracle_stores_750_to_999(ctest_t *test) { posting_view_oracle_run_range(test, 750u, 1000u); }
static void posting_view_oracle_stores_1000_to_1249(ctest_t *test) { posting_view_oracle_run_range(test, 1000u, 1250u); }
static void posting_view_oracle_stores_1250_to_1499(ctest_t *test) { posting_view_oracle_run_range(test, 1250u, 1500u); }
static void posting_view_oracle_stores_1500_to_1749(ctest_t *test) { posting_view_oracle_run_range(test, 1500u, 1750u); }
static void posting_view_oracle_stores_1750_to_1999(ctest_t *test) { posting_view_oracle_run_range(test, 1750u, ORACLE_STORES); }

static void posting_view_oracle_full_page_size_matrix(ctest_t *test) {
    uint64_t seed = 0x0f1e2d3c4b5a6978ull;
    posting_view_facts facts = posting_view_oracle_facts();
    oracle_query query = {.list = POSTING_VIEW_LIST_WAITING};
    CHECK(test, posting_view_wait_kit_open(&oracle_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    oracle_prev_posts = 0u;
    oracle_prev_pubs = 0u;
    oracle_prev_held = false;
    posting_view_oracle_seed_store(55u, &seed, false);
    facts.order = &oracle_scratch.order;
    posting_view_oracle_prime(&facts, query.list);
    query.pool_count = posting_view_oracle_gather_pool(&facts, &oracle_scratch.order);
    query.total = posting_view_oracle_listed_count(&oracle_scratch.order);
    query.pool_count = posting_view_oracle_sort_all(query.pool_count);
    for (uint32_t rows = 1u; rows <= ROWS_PAGE_ROWS; rows++) {
        query.rows = rows;
        for (uint32_t cursor_kind = 0u; cursor_kind < ORACLE_CURSORS; cursor_kind++) {
            query.after = posting_view_oracle_cursor_id(cursor_kind, query.pool_count);
            posting_view_oracle_expect_from_sorted(&query, &oracle_expected);
            posting_view_oracle_check_call(test, &facts, &query, &oracle_expected);
        }
    }
}

CTEST_SUITE("posting_view_waiting_oracle",
            {"stores_0_to_249", posting_view_oracle_stores_0_to_249},
            {"stores_250_to_499", posting_view_oracle_stores_250_to_499},
            {"stores_500_to_749", posting_view_oracle_stores_500_to_749},
            {"stores_750_to_999", posting_view_oracle_stores_750_to_999},
            {"stores_1000_to_1249", posting_view_oracle_stores_1000_to_1249},
            {"stores_1250_to_1499", posting_view_oracle_stores_1250_to_1499},
            {"stores_1500_to_1749", posting_view_oracle_stores_1500_to_1749},
            {"stores_1750_to_1999", posting_view_oracle_stores_1750_to_1999},
            {"full_page_size_matrix", posting_view_oracle_full_page_size_matrix})
