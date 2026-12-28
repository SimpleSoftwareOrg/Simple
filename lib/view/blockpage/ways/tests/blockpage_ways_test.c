#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/ways/blockpage_ways.h"

static char ways_test_room[4096];

static const char *ways_test_run(const blockpage_ways_foot *foot) {
    core_buf_t out;
    if (!core_buf_init(&out, ways_test_room, sizeof ways_test_room - 1u)) return "";
    blockpage_ways_foot_parts(&out, foot);
    ways_test_room[core_buf_len(&out)] = '\0';
    return ways_test_room;
}

static void blockpage_ways_test_t_row_and_column(ctest_t *test) {
    blockpage_ways_foot foot = {.earlier_address = core_str_from_cstr("/night/2027-01-15"),
                                .later_address = core_str_from_cstr("/night/2027-01-17"),
                                .wide = 360, .small_below = 360, .earlier_spoken = true, .later_spoken = false};
    const char *wide = ways_test_run(&foot);
    CHECK(test, strstr(wide, "\"component\":\"Row\",\"justify\":\"spaceBetween\"") != NULL);
    CHECK(test, strstr(wide, "/_/earlier_said") != NULL && strstr(wide, "/_/later_said") == NULL);
    foot.wide = 359;
    CHECK(test, strstr(ways_test_run(&foot), "\"component\":\"Column\",\"children\":[\"_earlier_row\",\"_later_row\"]") != NULL);
}

static void blockpage_ways_test_t_single_and_empty(ctest_t *test) {
    blockpage_ways_foot foot = {.later_address = core_str_from_cstr("/night/2027-01-17"), .wide = 390, .small_below = 360};
    CHECK(test, strstr(ways_test_run(&foot), "\"justify\":\"end\",\"children\":[\"_later_row\"]") != NULL);
    foot.later_address = (core_str_t){0};
    CHECK_EQ_STR(test, ways_test_run(&foot), "");
}

CTEST_SUITE("blockpage_ways",
            {"row_and_column", blockpage_ways_test_t_row_and_column},
            {"single_and_empty", blockpage_ways_test_t_single_and_empty})
