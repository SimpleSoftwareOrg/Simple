#include "apps/factory/launch/tests/launchpart.h"
#include "ctest/ctest.h"

static void a_window_opens_and_ends_the_factory(ctest_t *test) {
    CHECK(test, launchpart_passes("window"));
}

static void a_second_launch_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("second_launch"));
}

static void a_call_reaches_the_factory(ctest_t *test) {
    CHECK(test, launchpart_passes("call"));
}

static void a_call_without_a_good_answer_fails(ctest_t *test) {
    CHECK(test, launchpart_passes("call_error"));
}

static void the_token_is_kept_over_a_restart(ctest_t *test) {
    CHECK(test, launchpart_passes("token"));
}

static void a_stop_ends_what_was_started(ctest_t *test) {
    CHECK(test, launchpart_passes("stop"));
}

static void a_newer_window_gets_its_title(ctest_t *test) {
    CHECK(test, launchpart_passes("title"));
}

static void a_factory_that_dies_is_an_error(ctest_t *test) {
    CHECK(test, launchpart_passes("dying"));
}

static void a_hung_fetch_is_ended(ctest_t *test) {
    CHECK(test, launchpart_passes("hung_fetch"));
}

static void a_stop_ends_the_first_fetch(ctest_t *test) {
    CHECK(test, launchpart_passes("stop_at_start"));
}

static void a_stop_ends_a_later_fetch(ctest_t *test) {
    CHECK(test, launchpart_passes("stop_at_refresh"));
}

static void agy_starts_with_its_settings(ctest_t *test) {
    CHECK(test, launchpart_passes("agy"));
}

static void a_full_way_out_starts_agy(ctest_t *test) {
    CHECK(test, launchpart_passes("full_way_out"));
}

static void a_scan_that_finds_no_token_stops_agy(ctest_t *test) {
    CHECK(test, launchpart_passes("scan_1_agy"));
}

static void a_broken_scan_stops_agy(ctest_t *test) {
    CHECK(test, launchpart_passes("scan_2_agy"));
}

static void a_scan_that_finds_no_token_stops_opencode(ctest_t *test) {
    CHECK(test, launchpart_passes("scan_1_opencode"));
}

static void a_broken_scan_stops_opencode(ctest_t *test) {
    CHECK(test, launchpart_passes("scan_2_opencode"));
}

static void a_scan_blind_to_a_plain_file_stops_agy(ctest_t *test) {
    CHECK(test, launchpart_passes("plain_0_agy"));
}

static void a_scan_blind_to_a_plain_file_stops_opencode(ctest_t *test) {
    CHECK(test, launchpart_passes("plain_0_opencode"));
}

static void a_scan_that_sees_too_much_in_a_plain_file_stops_agy(ctest_t *test) {
    CHECK(test, launchpart_passes("plain_1_agy"));
}

static void a_scan_that_sees_too_much_in_a_plain_file_stops_opencode(ctest_t *test) {
    CHECK(test, launchpart_passes("plain_1_opencode"));
}

static void a_scan_that_breaks_on_a_plain_file_stops_agy(ctest_t *test) {
    CHECK(test, launchpart_passes("plain_2_agy"));
}

static void a_scan_that_breaks_on_a_plain_file_stops_opencode(ctest_t *test) {
    CHECK(test, launchpart_passes("plain_2_opencode"));
}

CTEST_SUITE("launch_program",
            {"a_window_opens_and_ends_the_factory", a_window_opens_and_ends_the_factory},
            {"a_second_launch_is_refused", a_second_launch_is_refused},
            {"a_call_reaches_the_factory", a_call_reaches_the_factory},
            {"a_call_without_a_good_answer_fails", a_call_without_a_good_answer_fails},
            {"the_token_is_kept_over_a_restart", the_token_is_kept_over_a_restart},
            {"a_stop_ends_what_was_started", a_stop_ends_what_was_started},
            {"a_newer_window_gets_its_title", a_newer_window_gets_its_title},
            {"a_factory_that_dies_is_an_error", a_factory_that_dies_is_an_error},
            {"a_hung_fetch_is_ended", a_hung_fetch_is_ended},
            {"a_stop_ends_the_first_fetch", a_stop_ends_the_first_fetch},
            {"a_stop_ends_a_later_fetch", a_stop_ends_a_later_fetch},
            {"agy_starts_with_its_settings", agy_starts_with_its_settings},
            {"a_full_way_out_starts_agy", a_full_way_out_starts_agy},
            {"a_scan_that_finds_no_token_stops_agy", a_scan_that_finds_no_token_stops_agy},
            {"a_broken_scan_stops_agy", a_broken_scan_stops_agy},
            {"a_scan_that_finds_no_token_stops_opencode", a_scan_that_finds_no_token_stops_opencode},
            {"a_broken_scan_stops_opencode", a_broken_scan_stops_opencode},
            {"a_scan_blind_to_a_plain_file_stops_agy", a_scan_blind_to_a_plain_file_stops_agy},
            {"a_scan_blind_to_a_plain_file_stops_opencode", a_scan_blind_to_a_plain_file_stops_opencode},
            {"a_scan_that_sees_too_much_in_a_plain_file_stops_agy", a_scan_that_sees_too_much_in_a_plain_file_stops_agy},
            {"a_scan_that_sees_too_much_in_a_plain_file_stops_opencode", a_scan_that_sees_too_much_in_a_plain_file_stops_opencode},
            {"a_scan_that_breaks_on_a_plain_file_stops_agy", a_scan_that_breaks_on_a_plain_file_stops_agy},
            {"a_scan_that_breaks_on_a_plain_file_stops_opencode", a_scan_that_breaks_on_a_plain_file_stops_opencode})
