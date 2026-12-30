#include <stdbool.h>
#include <stdint.h>

#include "posting_watch_page_kit.h"

static void posting_watch_page_run_range(ctest_t *test, uint32_t begin, uint32_t end) {
    posting_watch_page_open(test);
    for (uint32_t store = begin; store < end; store++) {
        const bool is_full = posting_watch_page_category(store) == POSTING_WATCH_PAGE_CATEGORY_FULL;
        posting_watch_page_check_store(test, store, is_full ? 0u : POSTING_WATCH_PAGE_EVERY_OFFSET);
    }
}

static void posting_watch_page_t_stores_0_to_24(ctest_t *test) {
    posting_watch_page_run_range(test, 0u, 25u);
}

static void posting_watch_page_t_stores_25_to_49(ctest_t *test) {
    posting_watch_page_run_range(test, 25u, 50u);
}

static void posting_watch_page_t_stores_50_to_74(ctest_t *test) {
    posting_watch_page_run_range(test, 50u, 75u);
}

static void posting_watch_page_t_stores_75_to_99(ctest_t *test) {
    posting_watch_page_run_range(test, 75u, 100u);
}

static void posting_watch_page_t_stores_100_to_124(ctest_t *test) {
    posting_watch_page_run_range(test, 100u, 125u);
}

static void posting_watch_page_t_stores_125_to_149(ctest_t *test) {
    posting_watch_page_run_range(test, 125u, 150u);
}

static void posting_watch_page_t_stores_150_to_174(ctest_t *test) {
    posting_watch_page_run_range(test, 150u, 175u);
}

static void posting_watch_page_t_stores_175_to_199(ctest_t *test) {
    posting_watch_page_run_range(test, 175u, 200u);
}

static void posting_watch_page_t_stores_200_to_224(ctest_t *test) {
    posting_watch_page_run_range(test, 200u, 225u);
}

static void posting_watch_page_t_stores_225_to_249(ctest_t *test) {
    posting_watch_page_run_range(test, 225u, 250u);
}

static void posting_watch_page_t_stores_250_to_274(ctest_t *test) {
    posting_watch_page_run_range(test, 250u, 275u);
}

static void posting_watch_page_t_stores_275_to_299(ctest_t *test) {
    posting_watch_page_run_range(test, 275u, POSTING_WATCH_PAGE_STORES);
}

static void posting_watch_page_t_seam_store(ctest_t *test) {
    posting_watch_page_open(test);
    posting_watch_page_check_store(test, 4u, POSTING_WATCH_PAGE_EVERY_OFFSET);
}

static void posting_watch_page_t_last_key_store(ctest_t *test) {
    posting_watch_page_open(test);
    posting_watch_page_check_store(test, 3u, POSTING_WATCH_PAGE_EVERY_OFFSET);
}

static void posting_watch_page_t_equal_rank_store(ctest_t *test) {
    uint64_t seed = POSTING_WATCH_PAGE_SEED ^ (7u * POSTING_WATCH_PAGE_STEP);
    uint32_t count;
    posting_watch_page_open(test);
    posting_watch_page_clear();
    count = posting_watch_page_seed_equal(&seed);
    CHECK_EQ_U64(test, posting_watch_page_sort_store(test), count);
    posting_watch_page_check_slot_at(test, 0u, 0u, count);
    posting_watch_page_check_slot_at(test, 1u, 1u, count);
    posting_watch_page_check_slot_at(test, 40u, 40u, count);
    posting_watch_page_check_slot_at(test, 41u, 41u, count);
    posting_watch_page_check_slot_at(test, 42u, 42u, count);
    posting_watch_page_check_slot_at(test, count - 2u, count - 2u, count);
    posting_watch_page_check_slot_at(test, count - 1u, count - 1u, count);
}

static void posting_watch_page_seed_rank_mix(void) {
    static const int64_t DAYS[5] = {3, 1, 5, 2, 4};
    for (uint32_t number = 1u; number <= 5u; number++) {
        posting_watch_page_add_post(number, EDITORIAL_POST_DRAFT,
                                    POSTING_WATCH_PAGE_NOW_UTC + DAYS[number - 1u] * 86400,
                                    POSTING_VIEW_BENCH_BASE_US);
        (void)posting_watch_page_add_alert(number - 1u, POSTING_ALERT_WEEK_CHANGED, number, number);
    }
}

static void posting_watch_page_t_rank_order_store(ctest_t *test) {
    static const uint32_t EXPECTED[5] = {1u, 3u, 0u, 4u, 2u};
    posting_watch_page_open(test);
    posting_watch_page_clear();
    posting_watch_page_seed_rank_mix();
    CHECK_EQ_U64(test, posting_watch_page_sort_store(test), 5u);
    for (uint32_t offset = 0u; offset < 5u; offset++) posting_watch_page_check_slot_at(test, offset, EXPECTED[offset], 5u);
}

static uint32_t posting_watch_page_seed_cost_store(ctest_t *test) {
    uint64_t state = 0x51a7b3c9d2e4f602ull;
    posting_watch_page_clear();
    posting_watch_page_seed_alerts(POSTING_WATCH_PAGE_FULL, &state);
    return posting_watch_page_sort_store(test);
}

static void posting_watch_page_t_cost_full_store(ctest_t *test) {
    uint64_t first;
    uint64_t last;
    uint32_t count;
    posting_watch_page_open(test);
    count = posting_watch_page_seed_cost_store(test);
    CHECK_EQ_U64(test, count, 512u);
    first = posting_watch_page_looked_at(0u, 16u);
    last = posting_watch_page_looked_at(496u, 16u);
    CHECK_EQ_U64(test, first, 69280u);
    CHECK_EQ_U64(test, last, 360256u);
}

CTEST_SUITE("posting_watch_alerts_page",
            {"stores_0_to_24", posting_watch_page_t_stores_0_to_24},
            {"stores_25_to_49", posting_watch_page_t_stores_25_to_49},
            {"stores_50_to_74", posting_watch_page_t_stores_50_to_74},
            {"stores_75_to_99", posting_watch_page_t_stores_75_to_99},
            {"stores_100_to_124", posting_watch_page_t_stores_100_to_124},
            {"stores_125_to_149", posting_watch_page_t_stores_125_to_149},
            {"stores_150_to_174", posting_watch_page_t_stores_150_to_174},
            {"stores_175_to_199", posting_watch_page_t_stores_175_to_199},
            {"stores_200_to_224", posting_watch_page_t_stores_200_to_224},
            {"stores_225_to_249", posting_watch_page_t_stores_225_to_249},
            {"stores_250_to_274", posting_watch_page_t_stores_250_to_274},
            {"stores_275_to_299", posting_watch_page_t_stores_275_to_299},
            {"seam_store", posting_watch_page_t_seam_store},
            {"last_key_store", posting_watch_page_t_last_key_store},
            {"equal_rank_store", posting_watch_page_t_equal_rank_store},
            {"rank_order_store", posting_watch_page_t_rank_order_store},
            {"cost_full_store", posting_watch_page_t_cost_full_store})
