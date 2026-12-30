#include "apps/factory/launch/tests/launchpart.h"
#include "ctest/ctest.h"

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

CTEST_SUITE("factory_launch_opencode",
            {"opencode_needs_a_folder_of_ways_out", opencode_needs_a_folder_of_ways_out},
            {"opencode_needs_a_place_with_a_stand_in", opencode_needs_a_place_with_a_stand_in},
            {"a_real_key_in_a_place_is_refused", a_real_key_in_a_place_is_refused},
            {"a_silent_way_out_stops_opencode", a_silent_way_out_stops_opencode},
            {"a_full_second_place_stops_opencode", a_full_second_place_stops_opencode})
