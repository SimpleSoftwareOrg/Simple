#include "apps/factory/launch/tests/launchpart.h"
#include "ctest/ctest.h"

static void a_missing_key_file_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("no_key_file"));
}

static void a_missing_second_place_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("no_second_place"));
}

static void a_second_place_must_answer(ctest_t *test) {
    CHECK(test, launchpart_passes("full_second_place"));
}

static void two_places_have_two_certificates(ctest_t *test) {
    CHECK(test, launchpart_passes("same_certificate"));
}

static void one_place_is_not_two(ctest_t *test) {
    CHECK(test, launchpart_passes("same_place"));
}

static void two_places_start_two_runs(ctest_t *test) {
    CHECK(test, launchpart_passes("two_places"));
}

static void another_engine_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("other_engine"));
}

static void no_time_for_a_fetch_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("zero_limit"));
}

static void less_than_no_time_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("negative_limit"));
}

static void a_word_is_no_time(ctest_t *test) {
    CHECK(test, launchpart_passes("word_limit"));
}

static void a_scan_that_cannot_run_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("plain_scan"));
}

static void a_missing_factory_said_is_named(ctest_t *test) {
    CHECK(test, launchpart_passes("no_said"));
}

static void a_missing_factory_disk_is_named(ctest_t *test) {
    CHECK(test, launchpart_passes("no_disk_program"));
}

static void missing_settings_are_named(ctest_t *test) {
    CHECK(test, launchpart_passes("no_settings"));
}

static void a_missing_timeout_is_named(ctest_t *test) {
    CHECK(test, launchpart_passes("no_timeout"));
}

static void three_runs_are_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("three_runs"));
}

static void two_runs_need_disk(ctest_t *test) {
    CHECK(test, launchpart_passes("little_disk"));
}

static void two_runs_need_a_large_machine(ctest_t *test) {
    CHECK(test, launchpart_passes("little_memory"));
}

static void two_runs_need_a_known_memory(ctest_t *test) {
    CHECK(test, launchpart_passes("unknown_memory"));
}

static void little_memory_starts_one_run(ctest_t *test) {
    CHECK(test, launchpart_passes("one_run"));
}

static void one_run_is_handed_on(ctest_t *test) {
    CHECK(test, launchpart_passes("given_run"));
}

static void no_number_of_runs_is_made_up(ctest_t *test) {
    CHECK(test, launchpart_passes("no_number"));
}

CTEST_SUITE("launch_settings",
            {"a_missing_key_file_is_refused", a_missing_key_file_is_refused},
            {"a_missing_second_place_is_refused", a_missing_second_place_is_refused},
            {"a_second_place_must_answer", a_second_place_must_answer},
            {"two_places_have_two_certificates", two_places_have_two_certificates},
            {"one_place_is_not_two", one_place_is_not_two},
            {"two_places_start_two_runs", two_places_start_two_runs},
            {"another_engine_is_refused", another_engine_is_refused},
            {"no_time_for_a_fetch_is_refused", no_time_for_a_fetch_is_refused},
            {"less_than_no_time_is_refused", less_than_no_time_is_refused},
            {"a_word_is_no_time", a_word_is_no_time},
            {"a_scan_that_cannot_run_is_refused", a_scan_that_cannot_run_is_refused},
            {"a_missing_factory_said_is_named", a_missing_factory_said_is_named},
            {"a_missing_factory_disk_is_named", a_missing_factory_disk_is_named},
            {"missing_settings_are_named", missing_settings_are_named},
            {"a_missing_timeout_is_named", a_missing_timeout_is_named},
            {"three_runs_are_refused", three_runs_are_refused},
            {"two_runs_need_disk", two_runs_need_disk},
            {"two_runs_need_a_large_machine", two_runs_need_a_large_machine},
            {"two_runs_need_a_known_memory", two_runs_need_a_known_memory},
            {"little_memory_starts_one_run", little_memory_starts_one_run},
            {"one_run_is_handed_on", one_run_is_handed_on},
            {"no_number_of_runs_is_made_up", no_number_of_runs_is_made_up})
