#include "ctest/ctest.h"
#include "lib/view/pageblocks/moment/pageblocks_moment.h"

static may_person moment_test_one;
static may_person moment_test_two;

static void moment_test_fill(may_person *person, uint16_t area, uint8_t level, int64_t until_s) {
    *person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE, .count = 1};
    person->rights[0] = (may_right){.area = area, .level = level, .until_s = until_s};
}

static void t_right_ending_between_two_moments(ctest_t *test) {
    moment_test_fill(&moment_test_one, 1, MAY_SEE, 100);
    CHECK(test, pageblocks_same_person(&moment_test_one, 50, &moment_test_one, 99));
    CHECK(test, !pageblocks_same_person(&moment_test_one, 50, &moment_test_one, 150));
    CHECK(test, !pageblocks_same_person(&moment_test_one, 150, &moment_test_one, 50));
    CHECK(test, pageblocks_same_person(&moment_test_one, 101, &moment_test_one, 200));
}

static void t_right_ending_exactly_at_the_second(ctest_t *test) {
    moment_test_fill(&moment_test_one, 2, MAY_CHANGE, 1000);
    CHECK(test, pageblocks_same_person(&moment_test_one, 999, &moment_test_one, 999));
    CHECK(test, !pageblocks_same_person(&moment_test_one, 999, &moment_test_one, 1000));
    CHECK(test, pageblocks_same_person(&moment_test_one, 1000, &moment_test_one, 1000));
    CHECK(test, pageblocks_same_person(&moment_test_one, 1000, &moment_test_one, 1001));
}

static void t_clock_of_zero(ctest_t *test) {
    moment_test_fill(&moment_test_one, 1, MAY_SEE, 500);
    CHECK(test, pageblocks_same_person(&moment_test_one, 0, &moment_test_one, 0));
    CHECK(test, !pageblocks_same_person(&moment_test_one, 0, &moment_test_one, 100));
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_one, 0));
    CHECK(test, pageblocks_same_person(&moment_test_one, 0, &moment_test_one, 500));
    CHECK(test, pageblocks_same_person(&moment_test_one, 500, &moment_test_one, 0));
}

static void t_different_count_level_area_flags_person_end(ctest_t *test) {
    moment_test_fill(&moment_test_one, 1, MAY_SEE, 500);
    moment_test_two = moment_test_one;
    moment_test_two.count = 2;
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
    moment_test_fill(&moment_test_two, 1, MAY_CHANGE, 500);
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
    moment_test_fill(&moment_test_two, 2, MAY_SEE, 500);
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
    moment_test_fill(&moment_test_two, 1, MAY_SEE, 600);
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
    moment_test_two = moment_test_one;
    moment_test_two.flags = 0;
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
    moment_test_two = moment_test_one;
    moment_test_two.person = 8;
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
}

static void t_right_without_end_and_max_count(ctest_t *test) {
    moment_test_fill(&moment_test_one, 1, MAY_SEE, 0);
    CHECK(test, pageblocks_same_person(&moment_test_one, 0, &moment_test_one, 900000));
    CHECK(test, pageblocks_same_person(&moment_test_one, 100, &moment_test_one, 0));
    moment_test_one = (may_person){.person = 7, .flags = MAY_IS_ACTIVE, .count = 16};
    moment_test_two = moment_test_one;
    moment_test_two.rights[15] = (may_right){.area = 3, .level = MAY_SEE, .until_s = 0};
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
    moment_test_one.count = 17;
    moment_test_two.count = 17;
    CHECK(test, !pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
    moment_test_two.rights[15] = moment_test_one.rights[15];
    CHECK(test, pageblocks_same_person(&moment_test_one, 100, &moment_test_two, 100));
}

CTEST_SUITE("pageblocks_moment", {"right_ending_between_two_moments", t_right_ending_between_two_moments},
            {"right_ending_exactly_at_the_second", t_right_ending_exactly_at_the_second}, {"clock_of_zero", t_clock_of_zero},
            {"different_count_level_area_flags_person_end", t_different_count_level_area_flags_person_end},
            {"right_without_end_and_max_count", t_right_without_end_and_max_count})
