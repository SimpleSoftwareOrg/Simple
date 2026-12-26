#include "lib/ds/landrevert/landrevert.h"

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"

enum { FIRST = 1000000, COMBINATIONS = 1024 };

static landrevert_facts clear_fault(void) {
    return (landrevert_facts){.with_it = {.reds = 3},
                              .without_it = {.greens = 3},
                              .now_s = FIRST,
                              .always_steady = true,
                              .fits = true,
                              .nothing_built_on_it = true,
                              .keeps_layouts = true,
                              .is_no_taking_back = true,
                              .never_came_back = true,
                              .leaves_protected_files = true};
}

static void only(ctest_t *test, const landrevert_facts *facts, uint32_t reasons) {
    landrevert_answer answer = landrevert_may(facts);
    CHECK_EQ_U64(test, answer.reasons, reasons);
    CHECK_EQ_U64(test, answer.who, reasons == 0 ? LANDREVERT_MACHINE : LANDREVERT_READER);
}

static void with_it(ctest_t *test, landrevert_counts counts, uint32_t reasons) {
    landrevert_facts facts = clear_fault();
    facts.with_it = counts;
    only(test, &facts, reasons);
}

static void without_it(ctest_t *test, landrevert_counts counts, uint32_t reasons) {
    landrevert_facts facts = clear_fault();
    facts.without_it = counts;
    only(test, &facts, reasons);
}

static void at_time(ctest_t *test, uint32_t now_s, landrevert_facts facts, uint32_t reasons) {
    facts.now_s = now_s;
    only(test, &facts, reasons);
}

static landrevert_facts taken_back(uint32_t count, uint32_t one_s, uint32_t other_s) {
    landrevert_facts facts = clear_fault();
    facts.taken_back = count;
    facts.taken_back_s[0] = one_s;
    facts.taken_back_s[1] = other_s;
    return facts;
}

static void t_a_clear_fault_is_taken_back(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    only(test, &facts, 0);
    facts.with_it.reds = 8;
    facts.without_it.greens = 60;
    only(test, &facts, 0);
    facts.with_it.reds = UINT32_MAX;
    facts.without_it.greens = UINT32_MAX;
    only(test, &facts, 0);
}

static void t_three_reds_with_it_are_needed(ctest_t *test) {
    with_it(test, (landrevert_counts){.reds = 2, .greens = 0}, LANDREVERT_NOT_RED_WITH_IT);
    with_it(test, (landrevert_counts){.reds = 0, .greens = 0}, LANDREVERT_NOT_RED_WITH_IT);
    with_it(test, (landrevert_counts){.reds = 3, .greens = 1}, LANDREVERT_NOT_RED_WITH_IT);
    with_it(test, (landrevert_counts){.reds = 60, .greens = 1}, LANDREVERT_NOT_RED_WITH_IT);
}

static void t_three_greens_without_it_are_needed(ctest_t *test) {
    without_it(test, (landrevert_counts){.reds = 0, .greens = 2}, LANDREVERT_NOT_GREEN_WITHOUT_IT);
    without_it(test, (landrevert_counts){.reds = 0, .greens = 0}, LANDREVERT_NOT_GREEN_WITHOUT_IT);
    without_it(test, (landrevert_counts){.reds = 1, .greens = 3}, LANDREVERT_NOT_GREEN_WITHOUT_IT);
    without_it(test, (landrevert_counts){.reds = 1, .greens = 60}, LANDREVERT_NOT_GREEN_WITHOUT_IT);
}

static void t_an_unsteady_check_goes_to_a_reader(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    facts.always_steady = false;
    only(test, &facts, LANDREVERT_UNSTEADY);
}

static void t_a_conflict_goes_to_a_reader(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    facts.fits = false;
    only(test, &facts, LANDREVERT_DOES_NOT_FIT);
}

static void t_what_others_build_on_goes_to_a_reader(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    facts.nothing_built_on_it = false;
    only(test, &facts, LANDREVERT_BUILT_ON);
}

static void t_a_permanent_layout_goes_to_a_reader(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    facts.keeps_layouts = false;
    only(test, &facts, LANDREVERT_CHANGES_LAYOUT);
}

static void t_a_taking_back_is_not_taken_back(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    facts.is_no_taking_back = false;
    only(test, &facts, LANDREVERT_TAKES_BACK);
}

static void t_one_that_came_back_goes_to_a_reader(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    facts.never_came_back = false;
    only(test, &facts, LANDREVERT_CAME_BACK);
}

static void t_a_protected_file_goes_to_a_reader(ctest_t *test) {
    landrevert_facts facts = clear_fault();
    facts.leaves_protected_files = false;
    only(test, &facts, LANDREVERT_PROTECTED_FILE);
}

static void t_two_a_day_and_no_third(ctest_t *test) {
    landrevert_facts in_order = taken_back(2, FIRST, FIRST + 100);
    landrevert_facts turned = taken_back(2, FIRST + 100, FIRST);
    at_time(test, FIRST + 100, in_order, LANDREVERT_TWO_A_DAY);
    at_time(test, FIRST + 86399, in_order, LANDREVERT_TWO_A_DAY);
    at_time(test, FIRST + 86400, in_order, 0);
    at_time(test, FIRST + 100, turned, LANDREVERT_TWO_A_DAY);
    at_time(test, FIRST + 86399, turned, LANDREVERT_TWO_A_DAY);
    at_time(test, FIRST + 86400, turned, 0);
}

static void t_one_a_day_leaves_room(ctest_t *test) {
    at_time(test, FIRST, taken_back(1, FIRST, 0), 0);
    at_time(test, FIRST + 86399, taken_back(1, FIRST, 0), 0);
}

static void t_an_unfilled_place_does_not_count(ctest_t *test) {
    at_time(test, FIRST, taken_back(1, FIRST, FIRST), 0);
    at_time(test, FIRST, taken_back(0, FIRST, FIRST), 0);
}

static void t_a_clock_that_was_put_back_is_strict(ctest_t *test) {
    at_time(test, FIRST, taken_back(2, FIRST + 1, FIRST + 2), LANDREVERT_TWO_A_DAY);
    at_time(test, FIRST, taken_back(2, FIRST + 1, FIRST - 86400), 0);
}

static void t_the_first_day_and_the_last_second(ctest_t *test) {
    at_time(test, 100, taken_back(2, 0, 50), LANDREVERT_TWO_A_DAY);
    at_time(test, UINT32_MAX, taken_back(2, UINT32_MAX - 86399, UINT32_MAX), LANDREVERT_TWO_A_DAY);
    at_time(test, UINT32_MAX, taken_back(2, UINT32_MAX - 86400, UINT32_MAX), 0);
}

static void t_more_than_two_places_are_refused(ctest_t *test) {
    at_time(test, FIRST, taken_back(3, 0, 0), LANDREVERT_TWO_A_DAY);
    at_time(test, FIRST, taken_back(UINT32_MAX, 0, 0), LANDREVERT_TWO_A_DAY);
}

static void t_every_reason_is_named(ctest_t *test) {
    landrevert_facts facts = taken_back(2, FIRST, FIRST);
    facts.with_it.reds = 2;
    facts.keeps_layouts = false;
    facts.leaves_protected_files = false;
    only(test, &facts, LANDREVERT_NOT_RED_WITH_IT | LANDREVERT_CHANGES_LAYOUT | LANDREVERT_TWO_A_DAY | LANDREVERT_PROTECTED_FILE);
}

static void t_an_empty_record_goes_to_a_reader(ctest_t *test) {
    landrevert_facts facts = {0};
    only(test, &facts, 895);
}

static landrevert_facts broken(uint32_t bits) {
    landrevert_facts facts = taken_back((bits & 128u) != 0 ? 2 : 0, FIRST, FIRST);
    if ((bits & 1u) != 0) facts.with_it.reds = 2;
    if ((bits & 2u) != 0) facts.without_it.greens = 2;
    facts.always_steady = (bits & 4u) == 0;
    facts.fits = (bits & 8u) == 0;
    facts.nothing_built_on_it = (bits & 16u) == 0;
    facts.keeps_layouts = (bits & 32u) == 0;
    facts.is_no_taking_back = (bits & 64u) == 0;
    facts.never_came_back = (bits & 256u) == 0;
    facts.leaves_protected_files = (bits & 512u) == 0;
    return facts;
}

static void t_one_of_1024_gives_the_machine(ctest_t *test) {
    uint32_t machines = 0;
    for (uint32_t bits = 0; bits < COMBINATIONS; bits++) {
        landrevert_facts facts = broken(bits);
        only(test, &facts, bits);
        if (landrevert_may(&facts).who == LANDREVERT_MACHINE) machines++;
    }
    CHECK_EQ_U64(test, machines, 1);
}

CTEST_SUITE("landrevert",
            {"a_clear_fault_is_taken_back", t_a_clear_fault_is_taken_back},
            {"three_reds_with_it_are_needed", t_three_reds_with_it_are_needed},
            {"three_greens_without_it_are_needed", t_three_greens_without_it_are_needed},
            {"an_unsteady_check_goes_to_a_reader", t_an_unsteady_check_goes_to_a_reader},
            {"a_conflict_goes_to_a_reader", t_a_conflict_goes_to_a_reader},
            {"what_others_build_on_goes_to_a_reader", t_what_others_build_on_goes_to_a_reader},
            {"a_permanent_layout_goes_to_a_reader", t_a_permanent_layout_goes_to_a_reader},
            {"a_taking_back_is_not_taken_back", t_a_taking_back_is_not_taken_back},
            {"one_that_came_back_goes_to_a_reader", t_one_that_came_back_goes_to_a_reader},
            {"a_protected_file_goes_to_a_reader", t_a_protected_file_goes_to_a_reader},
            {"two_a_day_and_no_third", t_two_a_day_and_no_third},
            {"one_a_day_leaves_room", t_one_a_day_leaves_room},
            {"an_unfilled_place_does_not_count", t_an_unfilled_place_does_not_count},
            {"a_clock_that_was_put_back_is_strict", t_a_clock_that_was_put_back_is_strict},
            {"the_first_day_and_the_last_second", t_the_first_day_and_the_last_second},
            {"more_than_two_places_are_refused", t_more_than_two_places_are_refused},
            {"every_reason_is_named", t_every_reason_is_named},
            {"an_empty_record_goes_to_a_reader", t_an_empty_record_goes_to_a_reader},
            {"one_of_1024_gives_the_machine", t_one_of_1024_gives_the_machine})
