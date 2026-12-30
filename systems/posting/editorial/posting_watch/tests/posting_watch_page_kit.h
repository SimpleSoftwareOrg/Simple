#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_TESTS_POSTING_WATCH_PAGE_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_TESTS_POSTING_WATCH_PAGE_KIT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

enum {
    POSTING_WATCH_PAGE_NOW_UTC = 1800000000,
    POSTING_WATCH_PAGE_STORES = 300,
    POSTING_WATCH_PAGE_FULL = 512,
    POSTING_WATCH_PAGE_CATEGORY_FULL = 5,
    POSTING_WATCH_PAGE_EVERY_OFFSET = 0x7f
};

static const uint64_t POSTING_WATCH_PAGE_SEED = 0x51a7b3c9d2e4f601ull;
static const uint64_t POSTING_WATCH_PAGE_STEP = 0x9e3779b97f4a7c15ull;

void posting_watch_page_open(ctest_t *test);
void posting_watch_page_clear(void);
void posting_watch_page_add_post(uint32_t number, uint8_t state, int64_t start_utc, int64_t stamp_us);
posting_alert_record *posting_watch_page_add_alert(uint32_t slot, uint8_t kind, uint32_t post_number,
                                                   uint32_t subject_number) __attribute__((warn_unused_result));
void posting_watch_page_seed_alerts(uint32_t count, uint64_t *seed);
uint32_t posting_watch_page_seed_equal(uint64_t *seed) __attribute__((warn_unused_result));
uint32_t posting_watch_page_category(uint32_t store) __attribute__((warn_unused_result));
uint32_t posting_watch_page_sort_store(ctest_t *test) __attribute__((warn_unused_result));
void posting_watch_page_run(uint32_t offset, uint16_t limit);
void posting_watch_page_check_slot_at(ctest_t *test, uint32_t offset, uint32_t slot, uint32_t count);
/* Bit n of which picks the n-th of the offsets 0, 1, 40, 41, 42, last, one before last. */
void posting_watch_page_check_store(ctest_t *test, uint32_t store, uint32_t which);
uint64_t posting_watch_page_looked_at(uint32_t offset, uint16_t limit) __attribute__((warn_unused_result));

#endif
