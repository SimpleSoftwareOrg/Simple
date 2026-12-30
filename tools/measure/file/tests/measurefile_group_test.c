#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/measure/file/tests/measurekit.h"

enum { TEST_MACHINE_RECORD = 504 };

static measurekit_run run;

static void t_one_group_each_ten_seconds(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    measurefile_turn(&run.file, measurekit_noon() + MEASUREFILE_GROUP_MS - 1);
    measurekit_step(&run, MEASUREKIT_OWN);
    CHECK_EQ_U64(test, measurekit_names(), 0);
    measurefile_turn(&run.file, measurekit_noon() + MEASUREFILE_GROUP_MS);
    CHECK(test, measurekit_has("m-20260101T120000-1.raw"));
    CHECK_EQ_U64(test, measurekit_read(folder, 1).groups, 1);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).said, 1);
    for (int64_t second = 11; second <= 60; second++) {
        measurekit_second(&run, measurekit_noon() + second * MEASUREKIT_SECOND_MS);
    }
    CHECK_EQ_U64(test, measurekit_read(folder, 1).groups, 5);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).files, 1);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void t_48_kib_end_a_group_earlier(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    uint32_t first = (MEASUREFILE_FIRST_GROUP_BYTES - 120) / TEST_MACHINE_RECORD;
    uint32_t later = MEASUREFILE_GROUP_BYTES / TEST_MACHINE_RECORD;
    measurekit_open(&run, folder, measurekit_noon());
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    for (uint32_t index = 0; index < first; index++) measurekit_machine(&run, MEASUREKIT_OWN);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).groups, 0);
    measurekit_machine(&run, MEASUREKIT_OWN);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).groups, 1);
    CHECK(test, measurekit_read(folder, 1).largest <= RAWFILE_FIRST_GROUP_MAX - RAWFILE_COMMIT_BYTES);
    for (uint32_t index = 1; index < later; index++) measurekit_machine(&run, MEASUREKIT_OWN);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).groups, 1);
    measurekit_machine(&run, MEASUREKIT_OWN);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).groups, 2);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).largest, later * TEST_MACHINE_RECORD);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void t_a_clock_that_goes_back_ends_the_group(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon() + MEASUREKIT_MINUTE_MS);
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    measurefile_turn(&run.file, measurekit_noon());
    CHECK_EQ_U64(test, measurekit_read(folder, 1).groups, 1);
    measurefile_turn(&run.file, -1);
    measurefile_turn(&run.file, INT64_MAX);
    CHECK_EQ_I64(test, run.file.now_ms, measurekit_noon());
}

static void t_each_hour_has_a_file_that_can_be_read_alone(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_tally tally;
    measurekit_open(&run, folder, measurekit_noon());
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    measurekit_source(&run, 8, 1);
    measurekit_step(&run, 8);
    measurekit_source(&run, 8, 2);
    measurefile_turn(&run.file, measurekit_noon() + MEASUREKIT_HOUR_MS - 1);
    measurekit_step(&run, MEASUREKIT_OWN);
    measurefile_turn(&run.file, measurekit_noon() + MEASUREKIT_HOUR_MS);
    tally = measurekit_read(folder, 1);
    CHECK_EQ_U64(test, tally.files, 1);
    CHECK_EQ_U64(test, tally.closed, 1);
    CHECK_EQ_U64(test, tally.said, 2);
    CHECK_EQ_U64(test, tally.sources, 3);
    measurekit_step(&run, 8);
    measurefile_close(&run.file);
    tally = measurekit_read(folder, 1);
    CHECK(test, measurekit_has("m-20260101T120000-1.raw") && measurekit_has("m-20260101T130000-1.raw"));
    CHECK_EQ_U64(test, tally.files, 2);
    CHECK_EQ_U64(test, tally.closed, 2);
    CHECK_EQ_U64(test, tally.said, 3);
    CHECK_EQ_U64(test, tally.sources, 5);
    CHECK_EQ_U64(test, tally.wrong, 0);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void t_the_source_that_was_silent_longest_gives_way(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    for (uint32_t source = 0; source < MEASUREFILE_SOURCES; source++) measurekit_source(&run, MEASUREKIT_OWN + source, 1);
    measurekit_step(&run, MEASUREKIT_OWN + 1);
    measurekit_source(&run, 1000, 1);
    measurekit_step(&run, MEASUREKIT_OWN + 1);
    CHECK_EQ_U64(test, run.file.lost, 0);
    measurekit_step(&run, MEASUREKIT_OWN + 2);
    CHECK_EQ_U64(test, run.file.lost, 1);
    measurekit_step(&run, MEASUREKIT_OWN);
    measurefile_turn(&run.file, measurekit_noon() + MEASUREKIT_HOUR_MS);
    measurekit_step(&run, 1000);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).sources, 2 * MEASUREFILE_SOURCES + 1);
    CHECK_EQ_U64(test, run.file.lost, 1);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void t_the_first_source_never_gives_way(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_open(&run, folder, measurekit_noon());
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    measurekit_source(&run, 1000, 1);
    measurekit_source(&run, MEASUREKIT_OWN, 2);
    measurekit_step(&run, 1000);
    for (uint32_t source = 2; source <= MEASUREFILE_SOURCES; source++) measurekit_source(&run, 1000 + source, 1);
    measurekit_step(&run, MEASUREKIT_OWN);
    CHECK_EQ_U64(test, run.file.lost, 0);
    measurekit_step(&run, 1000);
    CHECK_EQ_U64(test, run.file.lost, 1);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).closed, 1);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void refuse(ctest_t *test, ev_head head, const measure_step *step) {
    unsigned char payload[sizeof *step];
    uint64_t lost = run.file.lost;
    memcpy(payload, step, sizeof payload);
    measurekit_say(&run, &head, payload);
    CHECK_EQ_U64(test, run.file.lost, lost + 1u);
}

static void t_what_is_no_measurement_is_counted(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measure_step step = {.source = MEASUREKIT_OWN, .system = 1, .steps = 1};
    ev_head good = {.len = sizeof step, .kind = measurefile_kind(&measure_step_entry), .seq = 2};
    ev_head closed = {.len = sizeof(measure_closed), .kind = measurefile_kind(&measure_closed_entry), .seq = 2};
    measurekit_open(&run, folder, measurekit_noon());
    refuse(test, good, &step);
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    refuse(test, closed, &(measure_step){.source = MEASUREKIT_OWN});
    refuse(test, (ev_head){.len = good.len, .kind = 2, .seq = 2}, &step);
    refuse(test, (ev_head){.len = good.len, .kind = MEASUREFILE_FIRST_KIND + 11, .seq = 2}, &step);
    refuse(test, (ev_head){.len = good.len, .kind = good.kind, .seq = 1}, &step);
    refuse(test, (ev_head){.len = good.len, .kind = good.kind, .seq = 2, .cause = 1}, &step);
    refuse(test, (ev_head){.len = good.len, .kind = good.kind, .seq = 2, .reserved = 1}, &step);
    refuse(test, (ev_head){.len = good.len - 1u, .kind = good.kind, .seq = 2}, &step);
    refuse(test, good, &(measure_step){.source = MEASUREKIT_OWN, .system = 0, .steps = 1});
    refuse(test, good, &(measure_step){.source = MEASUREKIT_OWN, .system = 1, .steps = 1, .reserved = {1}});
    refuse(test, good, &(measure_step){.source = 8, .system = 1, .steps = 1});
    measurekit_step(&run, MEASUREKIT_OWN);
    measurefile_close(&run.file);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).dropped, 11);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).total, 11);
    CHECK_EQ_U64(test, measurekit_read(folder, 1).said, 1);
    CHECK(test, measurekit_balanced(&run, folder));
}

static void t_the_next_start_has_the_next_number(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_put("m-20260101T100000-41.raw", "older");
    measurekit_put("m-20260101T110000-9.raw", "newer");
    measurekit_open(&run, folder, measurekit_noon());
    CHECK_EQ_U64(test, run.file.start, 42);
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    measurefile_close(&run.file);
    CHECK(test, measurekit_has("m-20260101T120000-42.raw"));
    measurekit_open(&run, folder, measurekit_noon());
    CHECK_EQ_U64(test, run.file.start, 43);
}

static void t_a_file_that_exists_is_never_written(ctest_t *test) {
    ports_kfs_t folder = measurekit_folder();
    measurekit_put("m-20260101T120000-4294967295.raw", "taken");
    measurekit_remember();
    measurekit_open(&run, folder, measurekit_noon());
    CHECK_EQ_U64(test, run.file.start, UINT32_MAX);
    measurekit_second(&run, measurekit_noon());
    measurefile_close(&run.file);
    CHECK(test, measurekit_unchanged());
    CHECK_EQ_U64(test, measurekit_names(), 1);
    CHECK_EQ_U64(test, run.file.lost, 1);
    measurekit_second(&run, measurekit_noon() + MEASUREKIT_SECOND_MS);
    measurefile_close(&run.file);
    measurekit_remember();
    measurekit_second(&run, measurekit_noon() + MEASUREKIT_SECOND_MS);
    measurefile_close(&run.file);
    CHECK(test, measurekit_unchanged());
    CHECK_EQ_U64(test, measurekit_names(), 2);
    CHECK_EQ_U64(test, run.file.lost, 2);
}

static void t_the_kinds_are_those_of_the_first_scope(ctest_t *test) {
    CHECK_EQ_U64(test, measurefile_kind(&measure_source_entry), 4096);
    CHECK_EQ_U64(test, measurefile_kind(&measure_lost_entry), 4105);
    CHECK_EQ_U64(test, measurefile_kind(&measure_closed_entry), 4106);
    CHECK_EQ_U64(test, measurefile_kind(&ev_rt_started_entry), EV_NO_KIND);
}

CTEST_SUITE("measurefile_group",
            {"one_group_each_ten_seconds", t_one_group_each_ten_seconds},
            {"48_kib_end_a_group_earlier", t_48_kib_end_a_group_earlier},
            {"a_clock_that_goes_back_ends_the_group", t_a_clock_that_goes_back_ends_the_group},
            {"each_hour_has_a_file_that_can_be_read_alone", t_each_hour_has_a_file_that_can_be_read_alone},
            {"the_source_that_was_silent_longest_gives_way", t_the_source_that_was_silent_longest_gives_way},
            {"the_first_source_never_gives_way", t_the_first_source_never_gives_way},
            {"what_is_no_measurement_is_counted", t_what_is_no_measurement_is_counted},
            {"the_next_start_has_the_next_number", t_the_next_start_has_the_next_number},
            {"a_file_that_exists_is_never_written", t_a_file_that_exists_is_never_written},
            {"the_kinds_are_those_of_the_first_scope", t_the_kinds_are_those_of_the_first_scope})
