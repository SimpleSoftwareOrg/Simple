#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_export/tests/cases_export_bench.h"

enum { OTHER_CASE = 600, HOUR_S = 3600, MICROS = 1000000 };

static void ready(ctest_t *test) {
    CHECK(test, export_reset());
    export_case_open(OTHER_CASE);
    export_ready(EXPORT_CASE, EXPORT_OWNER);
    CHECK_EQ_U64(test, export_count(CASES_EXPORTED), 1);
    export_ready(OTHER_CASE, EXPORT_SECOND);
    CHECK_EQ_U64(test, export_count(CASES_EXPORTED), 1);
}

static void check_left(ctest_t *test, uint32_t drops, bool first, bool second) {
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_DROP), drops);
    CHECK_EQ_I64(test, cases_export_of_case(export_book(), EXPORT_CASE) != NULL, first);
    CHECK_EQ_I64(test, cases_export_of_case(export_book(), OTHER_CASE) != NULL, second);
}

static void t_a_finished_export_is_recorded_once(ctest_t *test) {
    cases_exported record = {0};
    uint64_t stream = 0;
    CHECK(test, export_reset());
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    stream = export_stream();
    export_written_as(stream, EXPORT_OK);
    CHECK(test, export_output(CASES_EXPORTED, &record, sizeof record));
    CHECK_EQ_U64(test, record.case_id, EXPORT_CASE);
    CHECK_EQ_U64(test, record.editor, EXPORT_OWNER);
    CHECK_EQ_U64(test, record.bytes, 900);
    CHECK_EQ_I64(test, memcmp(record.hash, &stream, sizeof stream), 0);
    export_written_as(stream + 1000u, EXPORT_OK);
    CHECK_EQ_U64(test, export_count(CASES_EXPORTED), 0);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_DROP), 1);
}

static void t_the_file_goes_when_its_owner_is_one_no_longer(ctest_t *test) {
    ready(test);
    export_owners(false, true);
    check_left(test, 1, false, true);
    export_owners(true, false);
    check_left(test, 1, false, false);
}

static void t_an_owner_lost_while_it_is_made_gets_no_file(ctest_t *test) {
    uint64_t stream = 0;
    CHECK(test, export_reset());
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    stream = export_stream();
    export_owners(false, true);
    export_written_as(stream, EXPORT_OK);
    CHECK_EQ_U64(test, export_count(CASES_EXPORTED), 0);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_DROP), 1);
    CHECK(test, cases_export_of_case(export_book(), EXPORT_CASE) == NULL);
}

static void t_erasing_removes_the_files_at_once(ctest_t *test) {
    ready(test);
    export_erase(EXPORT_CASE, CASES_TARGET_CASE);
    check_left(test, 1, false, true);
    ready(test);
    export_erase(5, CASES_TARGET_PROFILE);
    check_left(test, 2, false, false);
}

static void t_an_erase_while_it_is_made_leaves_no_file(ctest_t *test) {
    static const uint8_t kinds[] = {CASES_TARGET_CASE, CASES_TARGET_PROFILE};
    for (uint32_t index = 0; index < sizeof kinds; index++) {
        uint64_t stream = 0;
        CHECK(test, export_reset());
        export_ask(EXPORT_CASE, EXPORT_OWNER);
        stream = export_stream();
        export_erase(EXPORT_CASE, kinds[index]);
        export_written_as(stream, EXPORT_OK);
        CHECK_EQ_U64(test, export_count(CASES_EXPORTED), 0);
        CHECK_EQ_U64(test, export_count(CASES_EXPORT_DROP), 1);
        CHECK(test, cases_export_of_case(export_book(), EXPORT_CASE) == NULL);
    }
}

static void t_the_tick_at_its_end_removes_it(ctest_t *test) {
    int64_t until_us = cases_export_until(export_time_us);
    ready(test);
    export_tick(until_us - 1);
    check_left(test, 0, true, true);
    export_tick(until_us);
    check_left(test, 2, false, false);
}

static void t_every_hour_of_two_years_ends_within_a_day(ctest_t *test) {
    int64_t from_s = export_time_us / MICROS;
    for (int64_t hour = 0; hour < 17544; hour++) {
        int64_t asked_us = (from_s + hour * HOUR_S) * MICROS;
        int64_t left_s = (cases_export_until(asked_us) - asked_us) / MICROS;
        if (left_s >= 11 * HOUR_S && left_s <= 24 * HOUR_S) continue;
        CHECK_EQ_I64(test, left_s, 0);
    }
    CHECK_EQ_I64(test, cases_export_until(export_time_us) / MICROS, 1797069600);
}

static void t_a_start_forgets_every_export_and_a_replay_agrees(ctest_t *test) {
    static cases_export_book before;
    ready(test);
    before = *export_book();
    CHECK(test, export_replay());
    CHECK_EQ_I64(test, memcmp(&before, export_book(), sizeof before), 0);
    export_start();
    CHECK(test, !cases_export_held(export_book()));
    CHECK(test, cases_export_of_case(export_book(), EXPORT_CASE) == NULL);
}

static void t_an_unanswered_one_can_be_asked_again(ctest_t *test) {
    uint64_t first = 0;
    CHECK(test, export_reset());
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    first = export_stream();
    export_at(export_time_us + (int64_t)CASES_EXPORT_OPEN_S * MICROS);
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_WRITE), 1);
    export_written_as(first, EXPORT_OK);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_DROP), 1);
    CHECK_EQ_U64(test, export_count(CASES_EXPORTED), 0);
}

CTEST_SUITE("cases_export_drop", {"a_finished_export_is_recorded_once", t_a_finished_export_is_recorded_once},
            {"the_file_goes_when_its_owner_is_one_no_longer", t_the_file_goes_when_its_owner_is_one_no_longer},
            {"an_owner_lost_while_it_is_made_gets_no_file", t_an_owner_lost_while_it_is_made_gets_no_file},
            {"erasing_removes_the_files_at_once", t_erasing_removes_the_files_at_once},
            {"an_erase_while_it_is_made_leaves_no_file", t_an_erase_while_it_is_made_leaves_no_file},
            {"the_tick_at_its_end_removes_it", t_the_tick_at_its_end_removes_it},
            {"every_hour_of_two_years_ends_within_a_day", t_every_hour_of_two_years_ends_within_a_day},
            {"a_start_forgets_every_export_and_a_replay_agrees", t_a_start_forgets_every_export_and_a_replay_agrees},
            {"an_unanswered_one_can_be_asked_again", t_an_unanswered_one_can_be_asked_again})
