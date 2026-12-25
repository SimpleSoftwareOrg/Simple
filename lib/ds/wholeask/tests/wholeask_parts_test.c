#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/wholeask/tests/wholeask_kit.h"
#include "lib/ds/wholeask/wholeask.h"

enum { UNKNOWN = 0 };

static uint32_t parts_for(const wholeask_time *times, uint32_t count, uint64_t goal_ms) {
    const wholeask_kit *kit = wholeask_kit_case(times, count);
    static wholeask_room room;
    return kit != NULL ? wholeask_parts(&kit->given, goal_ms, &room) : 0;
}

static void t_as_few_parts_as_reach_the_goal(ctest_t *test) {
    static const wholeask_time times[] = {{600, 1}, {500, 1}, {400, 1}, {300, 1}, {200, 1}, {100, 1}};
    static const uint64_t goals_ms[] = {2100, 2099, 1100, 1099, 700, 699, 0};
    static const uint32_t wanted[] = {1, 2, 2, 3, 3, 3, 3};
    for (size_t index = 0; index < sizeof wanted / sizeof wanted[0]; index++) {
        CHECK_EQ_U64(test, parts_for(times, 6, goals_ms[index]), wanted[index]);
    }
}

static void t_one_long_target_needs_no_third_machine(ctest_t *test) {
    static const wholeask_time times[] = {{900, 1}, {100, 1}, {100, 1}, {100, 1}};
    CHECK_EQ_U64(test, parts_for(times, 4, 1200), 1);
    CHECK_EQ_U64(test, parts_for(times, 4, 900), 2);
    CHECK_EQ_U64(test, parts_for(times, 4, 899), 2);
    CHECK_EQ_U64(test, parts_for(times, 4, 0), 2);
}

static void t_never_more_parts_than_targets(ctest_t *test) {
    static const wholeask_time times[] = {{900, 1}, {900, 1}};
    CHECK_EQ_U64(test, parts_for(times, 1, 0), 1);
    CHECK_EQ_U64(test, parts_for(times, 2, 0), 2);
    wholeask_kit *kit = wholeask_kit_case(times, 2);
    CHECK(test, kit != NULL && wholeask_kit_cut(kit, 2));
}

static void check_sum(ctest_t *test, const wholeask_time *times, uint32_t count, uint64_t sum_ms) {
    CHECK_EQ_U64(test, parts_for(times, count, sum_ms), 1);
    CHECK_EQ_U64(test, parts_for(times, count, sum_ms - 1u), 2);
}

static void t_an_unknown_target_counts_as_the_middle_of_its_kind(ctest_t *test) {
    static const wholeask_time eight[] = {{500, 3}, {UNKNOWN, 3}, {900, 3}, {100, 3}, {3000, 4}, {UNKNOWN, 4}, {1000, 4}, {300, 3}};
    static const wholeask_time other_kind[] = {{10, 1}, {UNKNOWN, 2}, {20, 1}, {900, 1}};
    static const wholeask_time nothing_known[] = {{UNKNOWN, 1}, {UNKNOWN, 4}};
    static const wholeask_time one_known[] = {{700, 1}, {UNKNOWN, 1}};
    check_sum(test, eight, 8, 7100);
    check_sum(test, other_kind, 4, 950);
    check_sum(test, nothing_known, 2, 2);
    check_sum(test, one_known, 2, 1400);
}

static void t_what_cannot_be_cut_is_one_part(ctest_t *test) {
    static const wholeask_time times[] = {{900, 1}, {900, 1}};
    wholeask_kit *kit = wholeask_kit_case(times, 2);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    CHECK_EQ_U64(test, wholeask_parts(&kit->given, 0, &kit->room), 2);
    kit->question.use = BUILDASK_LOOK;
    CHECK_EQ_U64(test, wholeask_parts(&kit->given, 0, &kit->room), 1);
    kit->question.use = BUILDASK_LAND;
    kit->question.image.bytes[0] = 9;
    CHECK_EQ_U64(test, wholeask_parts(&kit->given, 0, &kit->room), 1);
}

CTEST_SUITE("wholeask_parts", {"as_few_parts_as_reach_the_goal", t_as_few_parts_as_reach_the_goal},
            {"one_long_target_needs_no_third_machine", t_one_long_target_needs_no_third_machine},
            {"never_more_parts_than_targets", t_never_more_parts_than_targets},
            {"an_unknown_target_counts_as_the_middle_of_its_kind", t_an_unknown_target_counts_as_the_middle_of_its_kind},
            {"what_cannot_be_cut_is_one_part", t_what_cannot_be_cut_is_one_part})
