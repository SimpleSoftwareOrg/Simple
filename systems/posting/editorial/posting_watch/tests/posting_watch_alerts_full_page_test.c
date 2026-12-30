#include <stdint.h>

#include "posting_watch_page_kit.h"

/* The stores of 512 alerts among the 300 of the page test. Every answer for one is dear under the sanitizers,
   so their offsets stand here, a few to a case: 0 and 40, then 1 and 41, then 42 and the last two. */
enum {
    POSTING_WATCH_FULL_PAGE_FIRST = 0x05,
    POSTING_WATCH_FULL_PAGE_SECOND = 0x0a,
    POSTING_WATCH_FULL_PAGE_REST = 0x70
};

static void posting_watch_full_page_check(ctest_t *test, uint32_t store, uint32_t which) {
    posting_watch_page_open(test);
    CHECK_EQ_U64(test, posting_watch_page_category(store), POSTING_WATCH_PAGE_CATEGORY_FULL);
    posting_watch_page_check_store(test, store, which);
}

static void posting_watch_full_page_t_store_5_first(ctest_t *test) {
    posting_watch_full_page_check(test, 5u, POSTING_WATCH_FULL_PAGE_FIRST);
}

static void posting_watch_full_page_t_store_5_second(ctest_t *test) {
    posting_watch_full_page_check(test, 5u, POSTING_WATCH_FULL_PAGE_SECOND);
}

static void posting_watch_full_page_t_store_5_rest(ctest_t *test) {
    posting_watch_full_page_check(test, 5u, POSTING_WATCH_FULL_PAGE_REST);
}

static void posting_watch_full_page_t_store_50_first(ctest_t *test) {
    posting_watch_full_page_check(test, 50u, POSTING_WATCH_FULL_PAGE_FIRST);
}

static void posting_watch_full_page_t_store_50_second(ctest_t *test) {
    posting_watch_full_page_check(test, 50u, POSTING_WATCH_FULL_PAGE_SECOND);
}

static void posting_watch_full_page_t_store_50_rest(ctest_t *test) {
    posting_watch_full_page_check(test, 50u, POSTING_WATCH_FULL_PAGE_REST);
}

static void posting_watch_full_page_t_store_95_first(ctest_t *test) {
    posting_watch_full_page_check(test, 95u, POSTING_WATCH_FULL_PAGE_FIRST);
}

static void posting_watch_full_page_t_store_95_second(ctest_t *test) {
    posting_watch_full_page_check(test, 95u, POSTING_WATCH_FULL_PAGE_SECOND);
}

static void posting_watch_full_page_t_store_95_rest(ctest_t *test) {
    posting_watch_full_page_check(test, 95u, POSTING_WATCH_FULL_PAGE_REST);
}

static void posting_watch_full_page_t_store_140_first(ctest_t *test) {
    posting_watch_full_page_check(test, 140u, POSTING_WATCH_FULL_PAGE_FIRST);
}

static void posting_watch_full_page_t_store_140_second(ctest_t *test) {
    posting_watch_full_page_check(test, 140u, POSTING_WATCH_FULL_PAGE_SECOND);
}

static void posting_watch_full_page_t_store_140_rest(ctest_t *test) {
    posting_watch_full_page_check(test, 140u, POSTING_WATCH_FULL_PAGE_REST);
}

static void posting_watch_full_page_t_store_185_first(ctest_t *test) {
    posting_watch_full_page_check(test, 185u, POSTING_WATCH_FULL_PAGE_FIRST);
}

static void posting_watch_full_page_t_store_185_second(ctest_t *test) {
    posting_watch_full_page_check(test, 185u, POSTING_WATCH_FULL_PAGE_SECOND);
}

static void posting_watch_full_page_t_store_185_rest(ctest_t *test) {
    posting_watch_full_page_check(test, 185u, POSTING_WATCH_FULL_PAGE_REST);
}

static void posting_watch_full_page_t_store_230_first(ctest_t *test) {
    posting_watch_full_page_check(test, 230u, POSTING_WATCH_FULL_PAGE_FIRST);
}

static void posting_watch_full_page_t_store_230_second(ctest_t *test) {
    posting_watch_full_page_check(test, 230u, POSTING_WATCH_FULL_PAGE_SECOND);
}

static void posting_watch_full_page_t_store_230_rest(ctest_t *test) {
    posting_watch_full_page_check(test, 230u, POSTING_WATCH_FULL_PAGE_REST);
}

static void posting_watch_full_page_t_store_275_first(ctest_t *test) {
    posting_watch_full_page_check(test, 275u, POSTING_WATCH_FULL_PAGE_FIRST);
}

static void posting_watch_full_page_t_store_275_second(ctest_t *test) {
    posting_watch_full_page_check(test, 275u, POSTING_WATCH_FULL_PAGE_SECOND);
}

static void posting_watch_full_page_t_store_275_rest(ctest_t *test) {
    posting_watch_full_page_check(test, 275u, POSTING_WATCH_FULL_PAGE_REST);
}

CTEST_SUITE("posting_watch_alerts_full_page",
            {"store_5_first", posting_watch_full_page_t_store_5_first},
            {"store_5_second", posting_watch_full_page_t_store_5_second},
            {"store_5_rest", posting_watch_full_page_t_store_5_rest},
            {"store_50_first", posting_watch_full_page_t_store_50_first},
            {"store_50_second", posting_watch_full_page_t_store_50_second},
            {"store_50_rest", posting_watch_full_page_t_store_50_rest},
            {"store_95_first", posting_watch_full_page_t_store_95_first},
            {"store_95_second", posting_watch_full_page_t_store_95_second},
            {"store_95_rest", posting_watch_full_page_t_store_95_rest},
            {"store_140_first", posting_watch_full_page_t_store_140_first},
            {"store_140_second", posting_watch_full_page_t_store_140_second},
            {"store_140_rest", posting_watch_full_page_t_store_140_rest},
            {"store_185_first", posting_watch_full_page_t_store_185_first},
            {"store_185_second", posting_watch_full_page_t_store_185_second},
            {"store_185_rest", posting_watch_full_page_t_store_185_rest},
            {"store_230_first", posting_watch_full_page_t_store_230_first},
            {"store_230_second", posting_watch_full_page_t_store_230_second},
            {"store_230_rest", posting_watch_full_page_t_store_230_rest},
            {"store_275_first", posting_watch_full_page_t_store_275_first},
            {"store_275_second", posting_watch_full_page_t_store_275_second},
            {"store_275_rest", posting_watch_full_page_t_store_275_rest})
