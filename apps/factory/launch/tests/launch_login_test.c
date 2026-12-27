#include "apps/factory/launch/tests/launchpart.h"
#include "ctest/ctest.h"

static void an_older_scan_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("old_scan"));
}

static void a_scan_without_a_key_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("no_key"));
}

static void the_made_up_files_are_taken_away(ctest_t *test) {
    CHECK(test, launchpart_passes("made_up_files"));
}

static void a_login_may_begin_with_an_empty_line(ctest_t *test) {
    CHECK(test, launchpart_passes("login_start"));
}

static void a_login_that_was_cut_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("cut_login"));
}

static void a_key_is_no_login(ctest_t *test) {
    CHECK(test, launchpart_passes("key_as_login"));
}

static void a_key_in_quotes_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("key_in_quotes"));
}

static void a_key_with_a_second_line_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("key_second_line"));
}

static void a_key_behind_an_empty_line_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("key_empty_line"));
}

static void a_key_with_a_comment_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("key_comment"));
}

static void a_key_with_a_blank_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("key_blank"));
}

static void a_key_in_json_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("key_json"));
}

static void a_login_folder_others_can_open_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("login_folder_mode"));
}

static void a_login_others_can_read_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("login_file_mode"));
}

static void an_empty_login_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("login_empty"));
}

static void a_missing_login_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("no_login"));
}

static void a_missing_login_folder_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("no_login_folder"));
}

static void a_missing_way_out_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("no_way_out"));
}

static void another_way_out_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("other_way_out"));
}

static void a_silent_way_out_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("silent_way_out"));
}

static void a_folder_without_a_place_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("no_place"));
}

static void the_folder_of_one_place_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("old_place"));
}

static void one_place_named_alone_is_refused(ctest_t *test) {
    CHECK(test, launchpart_passes("named_place"));
}

CTEST_SUITE("launch_login",
            {"an_older_scan_is_refused", an_older_scan_is_refused},
            {"a_scan_without_a_key_is_refused", a_scan_without_a_key_is_refused},
            {"the_made_up_files_are_taken_away", the_made_up_files_are_taken_away},
            {"a_login_may_begin_with_an_empty_line", a_login_may_begin_with_an_empty_line},
            {"a_login_that_was_cut_is_refused", a_login_that_was_cut_is_refused},
            {"a_key_is_no_login", a_key_is_no_login},
            {"a_key_in_quotes_is_refused", a_key_in_quotes_is_refused},
            {"a_key_with_a_second_line_is_refused", a_key_with_a_second_line_is_refused},
            {"a_key_behind_an_empty_line_is_refused", a_key_behind_an_empty_line_is_refused},
            {"a_key_with_a_comment_is_refused", a_key_with_a_comment_is_refused},
            {"a_key_with_a_blank_is_refused", a_key_with_a_blank_is_refused},
            {"a_key_in_json_is_refused", a_key_in_json_is_refused},
            {"a_login_folder_others_can_open_is_refused", a_login_folder_others_can_open_is_refused},
            {"a_login_others_can_read_is_refused", a_login_others_can_read_is_refused},
            {"an_empty_login_is_refused", an_empty_login_is_refused},
            {"a_missing_login_is_refused", a_missing_login_is_refused},
            {"a_missing_login_folder_is_refused", a_missing_login_folder_is_refused},
            {"a_missing_way_out_is_refused", a_missing_way_out_is_refused},
            {"another_way_out_is_refused", another_way_out_is_refused},
            {"a_silent_way_out_is_refused", a_silent_way_out_is_refused},
            {"a_folder_without_a_place_is_refused", a_folder_without_a_place_is_refused},
            {"the_folder_of_one_place_is_refused", the_folder_of_one_place_is_refused},
            {"one_place_named_alone_is_refused", one_place_named_alone_is_refused})
