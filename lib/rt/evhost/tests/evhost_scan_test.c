#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

typedef struct scan_tally {
    uint32_t count;
    uint32_t stop_at;
    uint32_t out_of_order;
    uint64_t last_offset;
} scan_tally;

static bool tally_record(void *context, const rawfile_record *record) {
    scan_tally *tally = context;
    if (tally->count >= KIT_RECORDS) return false;
    if (record->offset <= tally->last_offset || record->offset != kit_records[tally->count].offset) tally->out_of_order++;
    tally->last_offset = record->offset;
    tally->count++;
    return tally->count != tally->stop_at;
}

static bool open_with_records(void) {
    evhost_kit_reset();
    if (kit_open_app(&pair_application) != EVHOST_OK) return false;
    if (evhost_kit_ask(21, ACT_EFFECT) != EVHOST_OK || evhost_kit_ask(22, ACT_EFFECT) != EVHOST_OK) return false;
    return kit_drain(NULL) == EVHOST_IDLE;
}

static void t_a_scan_visits_every_record_in_file_order(ctest_t *test) {
    scan_tally tally;
    uint32_t walked;
    memset(&tally, 0, sizeof tally);
    CHECK(test, open_with_records());
    walked = kit_walk();
    CHECK(test, walked > 2u && walked != UINT32_MAX);
    CHECK_EQ_I64(test, evhost_scan(&kit_host, tally_record, &tally), EVHOST_OK);
    CHECK_EQ_U64(test, tally.count, walked);
    CHECK_EQ_U64(test, tally.out_of_order, 0);
}

static void t_a_scan_stops_when_the_visit_says_so(ctest_t *test) {
    scan_tally tally;
    memset(&tally, 0, sizeof tally);
    tally.stop_at = 2;
    CHECK(test, open_with_records());
    (void)kit_walk();
    CHECK_EQ_I64(test, evhost_scan(&kit_host, tally_record, &tally), EVHOST_OK);
    CHECK_EQ_U64(test, tally.count, 2);
}

static void t_a_scan_needs_an_open_host_and_a_visit(ctest_t *test) {
    scan_tally tally;
    memset(&tally, 0, sizeof tally);
    CHECK(test, open_with_records());
    CHECK_EQ_I64(test, evhost_scan(&kit_host, NULL, &tally), EVHOST_ARG);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, evhost_scan(&kit_host, tally_record, &tally), EVHOST_NOT_OPEN);
    CHECK_EQ_U64(test, tally.count, 0);
}

CTEST_SUITE("evhost_scan",
           {"a_scan_visits_every_record_in_file_order", t_a_scan_visits_every_record_in_file_order},
           {"a_scan_stops_when_the_visit_says_so", t_a_scan_stops_when_the_visit_says_so},
           {"a_scan_needs_an_open_host_and_a_visit", t_a_scan_needs_an_open_host_and_a_visit})
