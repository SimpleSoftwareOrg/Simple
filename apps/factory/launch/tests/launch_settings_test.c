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

static void five_runs_are_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("five_runs"));
}

static void three_and_four_runs_need_disk(ctest_t *test) {
    CHECK(test, launchpart_passes("four_runs_disk"));
}

static void four_runs_need_a_large_machine(ctest_t *test) {
    CHECK(test, launchpart_passes("four_runs_memory"));
}

static void little_memory_starts_as_many_as_fit(ctest_t *test) {
    CHECK(test, launchpart_passes("fewer_runs"));
}

static void a_full_way_out_of_four_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("full_third_place"));
}

static void four_places_are_four_ways_out(ctest_t *test) {
    CHECK(test, launchpart_passes("four_places"));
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

static void opencode_needs_a_folder_of_ways_out(ctest_t *test) {
    CHECK(test, launchpart_passes("opencode_no_folder"));
}

static void opencode_needs_a_place_with_a_stand_in(ctest_t *test) {
    CHECK(test, launchpart_passes("opencode_no_place"));
}

static void a_real_key_in_a_place_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("opencode_real_key"));
}

static void a_silent_way_out_stops_opencode(ctest_t *test) {
    CHECK(test, launchpart_passes("opencode_silent"));
}

static void a_full_second_place_stops_opencode(ctest_t *test) {
    CHECK(test, launchpart_passes("opencode_full_place"));
}

CTEST_SUITE("launch_settings",
            {"opencode_needs_a_folder_of_ways_out", opencode_needs_a_folder_of_ways_out},
            {"opencode_needs_a_place_with_a_stand_in", opencode_needs_a_place_with_a_stand_in},
            {"a_real_key_in_a_place_is_refused", a_real_key_in_a_place_is_refused},
            {"a_silent_way_out_stops_opencode", a_silent_way_out_stops_opencode},
            {"a_full_second_place_stops_opencode", a_full_second_place_stops_opencode},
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
            {"five_runs_are_refused", five_runs_are_refused},
            {"three_and_four_runs_need_disk", three_and_four_runs_need_disk},
            {"four_runs_need_a_large_machine", four_runs_need_a_large_machine},
            {"little_memory_starts_as_many_as_fit", little_memory_starts_as_many_as_fit},
            {"a_full_way_out_of_four_is_refused", a_full_way_out_of_four_is_refused},
            {"four_places_are_four_ways_out", four_places_are_four_ways_out},
            {"two_runs_need_disk", two_runs_need_disk},
            {"two_runs_need_a_large_machine", two_runs_need_a_large_machine},
            {"two_runs_need_a_known_memory", two_runs_need_a_known_memory},
            {"little_memory_starts_one_run", little_memory_starts_one_run},
            {"one_run_is_handed_on", one_run_is_handed_on},
            {"no_number_of_runs_is_made_up", no_number_of_runs_is_made_up})
