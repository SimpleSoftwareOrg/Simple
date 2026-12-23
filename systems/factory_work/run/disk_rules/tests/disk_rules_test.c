#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog_records/run_result_records.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"

static const int64_t TEST_BASE_TIME = 1767323045000000LL;
static const int64_t TEST_SEVEN_DAYS = 604800000000LL;
static const int64_t TEST_SIX_DAYS_59M = 604740000000LL;
static const uint64_t TEST_RUN_ID = 42u;

static disk_run test_run;
static const disk_run *test_row;
static disk_facts test_facts;

static void disk_test_no_row(void) {
    (void)memset(&test_run, 0, sizeof test_run);
    test_row = NULL;
}

static void disk_test_set_row(uint64_t run_id, uint8_t stage, uint8_t pull_state) {
    test_run = (disk_run){.run_id = run_id, .stage = stage, .asked_us = TEST_BASE_TIME, .pull_state = pull_state};
    test_row = &test_run;
}

static void disk_test_set_facts(const char *name, uint8_t place, int64_t newest_us, int64_t now_us) {
    (void)memset(&test_facts, 0, sizeof test_facts);
    test_facts.name = core_str_from_cstr(name);
    test_facts.place = place;
    test_facts.newest_us = newest_us;
    test_facts.now_us = now_us;
    test_facts.whole = true;
    test_facts.changed = false;
    test_facts.mirror_whole = true;
}

static void test_null_and_bad_place(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME);
    got = disk_rules_judge(NULL, test_row);
    CHECK_EQ_U64(test, got.run_id, 0u);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NONE);
    test_facts.place = 4u;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NONE);
    test_facts.place = UINT8_MAX;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    test_facts.name.ptr = NULL;
    test_facts.name.len = 3u;
    test_facts.place = DISK_PLACE_RUNS;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
}

static void test_no_row_in_ledger(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NO_LEDGER_ROW);
    test_facts.place = DISK_PLACE_CACHES;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NO_LEDGER_ROW);
}

static void test_older_than_run_of_number(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_row(TEST_RUN_ID, DISK_STAGE_DISCARDED, RUN_PULL_MERGED);
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME - 1, TEST_BASE_TIME);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_OLDER_THAN_RUN);
    test_facts.place = DISK_PLACE_CACHES;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_OLDER_THAN_RUN);
    test_facts.newest_us = TEST_BASE_TIME;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_GARBAGE);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_DISCARDED);
}

typedef struct disk_test_want {
    uint8_t stage;
    uint8_t label;
    uint8_t reason;
} disk_test_want;

static const disk_test_want stage_wants[] = {
    {DISK_STAGE_NONE, DISK_LABEL_UNKNOWN, DISK_REASON_NO_LEDGER_ROW},
    {DISK_STAGE_AT_WORK, DISK_LABEL_KEEP, DISK_REASON_AT_WORK},
    {DISK_STAGE_READY, DISK_LABEL_KEEP, DISK_REASON_NOT_PUBLISHED},
    {DISK_STAGE_PUBLISHED, DISK_LABEL_KEEP, DISK_REASON_PULL_NOT_MERGED},
    {DISK_STAGE_DISCARDED, DISK_LABEL_GARBAGE, DISK_REASON_DISCARDED},
    {DISK_STAGE_FAILED, DISK_LABEL_UNKNOWN, DISK_REASON_FAILED}
};

static void test_every_stage_zero_to_255(ctest_t *test) {
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME);
    for (uint32_t value = 0u; value <= UINT8_MAX; value++) {
        uint32_t known = value <= DISK_STAGE_FAILED ? value : DISK_STAGE_FAILED;
        disk_verdict got;
        disk_test_set_row(TEST_RUN_ID, value & UINT8_MAX, 0u);
        got = disk_rules_judge(&test_facts, test_row);
        CHECK_EQ_U64(test, stage_wants[known].stage, known);
        CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
        CHECK_EQ_U64(test, got.label, stage_wants[known].label);
        CHECK_EQ_U64(test, got.reason, stage_wants[known].reason);
    }
}

static void test_row_of_another_run(ctest_t *test) {
    disk_verdict got;
    disk_test_set_row(TEST_RUN_ID + 1u, DISK_STAGE_DISCARDED, RUN_PULL_MERGED);
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NO_LEDGER_ROW);
}

static void test_run_to_look_up(ctest_t *test) {
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME);
    CHECK_EQ_U64(test, disk_rules_run(&test_facts), TEST_RUN_ID);
    test_facts.place = DISK_PLACE_CACHES;
    CHECK_EQ_U64(test, disk_rules_run(&test_facts), TEST_RUN_ID);
    test_facts.place = DISK_PLACE_WORK;
    CHECK_EQ_U64(test, disk_rules_run(&test_facts), 0u);
    test_facts.place = DISK_PLACE_OTHER;
    CHECK_EQ_U64(test, disk_rules_run(&test_facts), 0u);
    test_facts.place = DISK_PLACE_RUNS;
    test_facts.name = core_str_from_cstr("042");
    CHECK_EQ_U64(test, disk_rules_run(&test_facts), 0u);
    CHECK_EQ_U64(test, disk_rules_run(NULL), 0u);
}

static void test_published_pull_rules(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_row(TEST_RUN_ID, DISK_STAGE_PUBLISHED, RUN_PULL_MERGED);
    test_run.pull = 17u;
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_GARBAGE);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_PULL_MERGED);
    test_run.pull = 0u;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_KEEP);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_PULL_NOT_MERGED);
    test_run.pull = 17u;
    test_run.pull_state = RUN_PULL_OPEN;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_KEEP);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_PULL_NOT_MERGED);
    test_run.pull_state = RUN_PULL_CLOSED;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_KEEP);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_PULL_NOT_MERGED);
}

static void test_merged_but_running_again(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_row(TEST_RUN_ID, DISK_STAGE_AT_WORK, RUN_PULL_MERGED);
    test_run.pull = 17u;
    disk_test_set_facts("42", DISK_PLACE_CACHES, TEST_BASE_TIME, TEST_BASE_TIME);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, TEST_RUN_ID);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_KEEP);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_AT_WORK);
}

static void test_mirror_aside_age_checks(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_facts("mirror.aside-20260102T030405Z", DISK_PLACE_WORK, TEST_BASE_TIME, TEST_BASE_TIME + TEST_SEVEN_DAYS);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, 0u);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_GARBAGE);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_MIRROR_ASIDE);
    test_facts.now_us = TEST_BASE_TIME + TEST_SIX_DAYS_59M;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_MIRROR_TOO_NEW);
    test_facts.now_us = TEST_BASE_TIME + TEST_SEVEN_DAYS - 1;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_MIRROR_TOO_NEW);
    test_facts.now_us = TEST_BASE_TIME - 5000;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_MIRROR_TOO_NEW);
}

static void disk_test_age_edge(ctest_t *test, int64_t since_us) {
    test_facts.now_us = since_us + TEST_SEVEN_DAYS - 1;
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).reason, DISK_REASON_MIRROR_TOO_NEW);
    test_facts.now_us = since_us + TEST_SEVEN_DAYS;
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).label, DISK_LABEL_GARBAGE);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).reason, DISK_REASON_MIRROR_ASIDE);
}

static void test_old_files_set_aside_today(ctest_t *test) {
    int64_t old_us = TEST_BASE_TIME - 10 * TEST_SEVEN_DAYS;
    disk_test_set_facts("mirror.aside-20260102T030405Z", DISK_PLACE_WORK, old_us, TEST_BASE_TIME);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).reason, DISK_REASON_MIRROR_TOO_NEW);
    disk_test_age_edge(test, TEST_BASE_TIME);
}

static void test_old_name_with_new_file(ctest_t *test) {
    int64_t new_us = TEST_BASE_TIME + 10 * TEST_SEVEN_DAYS;
    disk_test_set_facts("gate-mirror.aside-20260102T030405Z", DISK_PLACE_WORK, new_us, new_us);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).reason, DISK_REASON_MIRROR_TOO_NEW);
    disk_test_age_edge(test, new_us);
}

static void test_set_aside_in_the_future(ctest_t *test) {
    disk_test_set_facts("mirror.aside-20260102T030405Z", DISK_PLACE_WORK, TEST_BASE_TIME - 10 * TEST_SEVEN_DAYS, TEST_BASE_TIME - 1);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).reason, DISK_REASON_MIRROR_TOO_NEW);
}

static void test_mirror_aside_guards_and_gate(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_facts("gate-mirror.aside-20260102T030405Z", DISK_PLACE_WORK, TEST_BASE_TIME, TEST_BASE_TIME + TEST_SEVEN_DAYS);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_GARBAGE);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_MIRROR_ASIDE);
    test_facts.mirror_whole = false;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_MIRROR_NOT_WHOLE);
    test_facts.mirror_whole = true;
    test_facts.run_preparing = true;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_RUN_PREPARING);
    test_facts.run_preparing = false;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_GARBAGE);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_MIRROR_ASIDE);
}

static void test_places_do_not_cross(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_row(TEST_RUN_ID, DISK_STAGE_DISCARDED, RUN_PULL_MERGED);
    disk_test_set_facts("42", DISK_PLACE_WORK, TEST_BASE_TIME, TEST_BASE_TIME);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, 0u);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    disk_test_set_facts("42", DISK_PLACE_OTHER, TEST_BASE_TIME, TEST_BASE_TIME);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, 0u);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    disk_test_set_facts("mirror.aside-20260102T030405Z", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME + TEST_SEVEN_DAYS);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NOT_RUN_NUMBER);
    disk_test_set_facts("mirror.aside-20260102T030405Z", DISK_PLACE_OTHER, TEST_BASE_TIME, TEST_BASE_TIME + TEST_SEVEN_DAYS);
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NONE);
}

static void disk_test_guard_pair(ctest_t *test, uint64_t want_id) {
    disk_verdict got;
    test_facts.whole = false;
    test_facts.changed = false;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, want_id);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NOT_WHOLE);
    test_facts.whole = true;
    test_facts.changed = true;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.run_id, want_id);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_CHANGED);
}

static void test_guard_on_every_garbage_row(ctest_t *test) {
    disk_test_no_row();
    disk_test_set_row(TEST_RUN_ID, DISK_STAGE_DISCARDED, 0u);
    disk_test_set_facts("42", DISK_PLACE_RUNS, TEST_BASE_TIME, TEST_BASE_TIME);
    disk_test_guard_pair(test, TEST_RUN_ID);
    disk_test_no_row();
    disk_test_set_row(TEST_RUN_ID, DISK_STAGE_PUBLISHED, RUN_PULL_MERGED);
    test_run.pull = 9u;
    disk_test_set_facts("42", DISK_PLACE_CACHES, TEST_BASE_TIME, TEST_BASE_TIME);
    disk_test_guard_pair(test, TEST_RUN_ID);
    disk_test_no_row();
    disk_test_set_facts("mirror.aside-20260102T030405Z", DISK_PLACE_WORK, TEST_BASE_TIME, TEST_BASE_TIME + TEST_SEVEN_DAYS);
    disk_test_guard_pair(test, 0u);
}

static void test_rebuild_thresholds_and_overflow(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_facts("scratch", DISK_PLACE_OTHER, TEST_BASE_TIME, TEST_BASE_TIME);
    test_facts.bytes = 1000u;
    test_facts.rebuild_bytes = 949u;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    test_facts.rebuild_bytes = 950u;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_REBUILD);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_REBUILDABLE);
    test_facts.bytes = 0u;
    test_facts.rebuild_bytes = 0u;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    test_facts.bytes = 100u;
    test_facts.rebuild_bytes = 150u;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_REBUILD);
    test_facts.bytes = UINT64_MAX;
    test_facts.rebuild_bytes = UINT64_MAX;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_REBUILD);
    test_facts.rebuild_bytes = UINT64_C(17524406870024074034);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, test_row).label, DISK_LABEL_UNKNOWN);
    test_facts.rebuild_bytes = UINT64_C(17524406870024074035);
    CHECK_EQ_U64(test, disk_rules_judge(&test_facts, test_row).label, DISK_LABEL_REBUILD);
}

static void test_rebuild_needs_a_whole_reading(ctest_t *test) {
    static const uint8_t places[] = {DISK_PLACE_WORK, DISK_PLACE_OTHER};
    for (size_t index = 0u; index < sizeof places / sizeof places[0]; index++) {
        disk_test_set_facts("extra", places[index], TEST_BASE_TIME, TEST_BASE_TIME);
        test_facts.bytes = 100u;
        test_facts.rebuild_bytes = 100u;
        CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).label, DISK_LABEL_REBUILD);
        test_facts.whole = false;
        CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).label, DISK_LABEL_UNKNOWN);
        CHECK_EQ_U64(test, disk_rules_judge(&test_facts, NULL).reason, DISK_REASON_NOT_WHOLE);
    }
}

static void test_rebuild_work_and_runs(ctest_t *test) {
    disk_verdict got;
    disk_test_no_row();
    disk_test_set_facts("extra", DISK_PLACE_WORK, TEST_BASE_TIME, TEST_BASE_TIME);
    test_facts.bytes = 100u;
    test_facts.rebuild_bytes = 95u;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_REBUILD);
    test_facts.place = DISK_PLACE_RUNS;
    got = disk_rules_judge(&test_facts, test_row);
    CHECK_EQ_U64(test, got.label, DISK_LABEL_UNKNOWN);
    CHECK_EQ_U64(test, got.reason, DISK_REASON_NOT_RUN_NUMBER);
}

CTEST_SUITE("disk_rules",
            {"null_and_bad_place", test_null_and_bad_place},
            {"no_row_in_ledger", test_no_row_in_ledger},
            {"older_than_run_of_number", test_older_than_run_of_number},
            {"every_stage_zero_to_255", test_every_stage_zero_to_255},
            {"row_of_another_run", test_row_of_another_run},
            {"run_to_look_up", test_run_to_look_up},
            {"published_pull_rules", test_published_pull_rules},
            {"merged_but_running_again", test_merged_but_running_again},
            {"mirror_aside_age_checks", test_mirror_aside_age_checks},
            {"old_files_set_aside_today", test_old_files_set_aside_today},
            {"old_name_with_new_file", test_old_name_with_new_file},
            {"set_aside_in_the_future", test_set_aside_in_the_future},
            {"mirror_aside_guards_and_gate", test_mirror_aside_guards_and_gate},
            {"places_do_not_cross", test_places_do_not_cross},
            {"guard_on_every_garbage_row", test_guard_on_every_garbage_row},
            {"rebuild_thresholds_and_overflow", test_rebuild_thresholds_and_overflow},
            {"rebuild_needs_a_whole_reading", test_rebuild_needs_a_whole_reading},
            {"rebuild_work_and_runs", test_rebuild_work_and_runs})
