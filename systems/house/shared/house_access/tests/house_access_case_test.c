#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_access/tests/house_access_bench.h"

static const uint8_t untargeted[] = {1, 2, 4, 10, 12, 17};
static const uint8_t targeted[] = {3, 5, 6, 7, 8, 9, 11, 15, 16, 18, 19, 20, 21};
static const uint8_t owner_only_targeted[] = {5, 9, 11, 15, 16, 18};

static void t_owner_may_do_every_action_on_a_live_case(ctest_t *test) {
    house_caller owner = house_bench_owner();
    const house_case_facts *target = house_bench_case(0, 5);
    for (size_t index = 0; index < sizeof targeted; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&owner, targeted[index], target, 100), 1, 1));
    }
    for (size_t index = 0; index < sizeof untargeted; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&owner, untargeted[index], NULL, 100), 1, 1));
    }
}

static void t_owner_gets_not_found_for_an_erased_or_missing_case(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_case_facts *target = house_bench_case(0, 5);
    target->erased = true;
    for (size_t index = 0; index < sizeof targeted; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&owner, targeted[index], target, 100), 3, 3));
        CHECK(test, house_bench_is(house_bench_on_case(&owner, targeted[index], NULL, 100), 3, 3));
    }
}

static void t_untargeted_actions_ignore_an_erased_target(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_case_facts *target = house_bench_case(0, 5);
    target->erased = true;
    for (size_t index = 0; index < sizeof untargeted; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&owner, untargeted[index], target, 100), 1, 1));
    }
}

static void t_unknown_actions_are_refused(ctest_t *test) {
    static const uint8_t unknown[] = {0, 22, 23, 255};
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 2);
    for (size_t index = 0; index < sizeof unknown; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&owner, unknown[index], target, 100), 2, 2));
        CHECK(test, house_bench_is(house_bench_on_case(&staff, unknown[index], target, 100), 2, 2));
        CHECK(test, house_bench_is(house_bench_on_case(&owner, unknown[index], NULL, 100), 2, 2));
    }
}

static void t_staff_may_list_search_and_list_people(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 1, NULL, 100), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 2, NULL, 100), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 12, NULL, 100), 1, 1));
}

static void t_staff_may_not_create_or_audit(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    staff.door = true;
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 4, NULL, 100), 2, 2));
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 17, NULL, 100), 2, 2));
}

static void t_bans_need_an_owner_or_the_door_role(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_caller owner = house_bench_owner();
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 10, NULL, 100), 2, 2));
    staff.door = true;
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 10, NULL, 100), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_case(&owner, 10, NULL, 100), 1, 1));
}

static void t_hidden_case_answers_like_a_missing_one(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_case_facts *erased = house_bench_case(1, 6);
    house_bench_grant(target, 10, 2);
    erased->erased = true;
    house_bench_grant(erased, 9, 2);
    for (size_t index = 0; index < sizeof targeted; index++) {
        house_verdict hidden = house_bench_on_case(&staff, targeted[index], target, 100);
        house_verdict missing = house_bench_on_case(&staff, targeted[index], NULL, 100);
        CHECK_EQ_U64(test, hidden.answer, 3);
        CHECK_EQ_U64(test, missing.answer, 3);
        CHECK_EQ_U64(test, hidden.audit, 2);
        CHECK_EQ_U64(test, missing.audit, 3);
        CHECK(test, house_bench_is(house_bench_on_case(&staff, targeted[index], erased, 100), 3, 3));
    }
}

static void t_view_grant_allows_get_and_media_get_only(ctest_t *test) {
    static const uint8_t refused[] = {5, 6, 7, 8, 9, 11, 15, 16, 18, 20, 21};
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 1);
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 3, target, 100), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 19, target, 100), 1, 1));
    for (size_t index = 0; index < sizeof refused; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&staff, refused[index], target, 100), 2, 2));
    }
}

static void t_contribute_grant_allows_entries_actions_and_attach(ctest_t *test) {
    static const uint8_t allowed[] = {3, 6, 7, 8, 19, 20};
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 2);
    for (size_t index = 0; index < sizeof allowed; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&staff, allowed[index], target, 100), 1, 1));
    }
    for (size_t index = 0; index < sizeof owner_only_targeted; index++) {
        CHECK(test, house_bench_is(house_bench_on_case(&staff, owner_only_targeted[index], target, 100), 2, 2));
    }
}

static void t_grant_lasts_through_its_end_day(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant_until(target, 9, 1, 100);
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 3, target, 99), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 3, target, 100), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_case(&staff, 3, target, 101), 3, 2));
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, 100), 1);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, 101), 0);
}

static void t_grant_end_day_holds_at_the_extremes(ctest_t *test) {
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant_until(target, 9, 2, INT32_MIN);
    house_bench_grant_until(target, 10, 1, INT32_MAX);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, INT32_MIN), 2);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, INT32_MIN + 1), 0);
    CHECK_EQ_U64(test, house_access_grant_level(target, 10, INT32_MAX), 1);
    CHECK_EQ_U64(test, house_access_grant_level(target, 10, INT32_MIN), 1);
}

static void t_grant_without_an_end_day_never_expires(ctest_t *test) {
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 2);
    target->grants[0].end_day = INT32_MIN;
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, INT32_MAX), 2);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, INT32_MIN), 2);
}

static void t_unknown_grant_levels_give_nothing(ctest_t *test) {
    static const uint8_t levels[] = {0, 3, 4, 255};
    house_caller staff = house_bench_staff(9);
    for (size_t index = 0; index < sizeof levels; index++) {
        house_case_facts *target = house_bench_case(0, 5);
        house_bench_grant(target, 9, levels[index]);
        CHECK_EQ_U64(test, house_access_grant_level(target, 9, 100), 0);
        CHECK(test, house_bench_is(house_bench_on_case(&staff, 3, target, 100), 3, 2));
    }
}

static void t_highest_live_grant_wins(ctest_t *test) {
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 1);
    house_bench_grant_until(target, 9, 2, 50);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, 50), 2);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, 51), 1);
    house_bench_grant(target, 9, 2);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, 51), 2);
}

static void t_grants_of_others_and_of_person_zero_give_nothing(ctest_t *test) {
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 10, 2);
    house_bench_grant(target, 0, 2);
    CHECK_EQ_U64(test, house_access_grant_level(target, 9, 100), 0);
    CHECK_EQ_U64(test, house_access_grant_level(target, 10, 100), 2);
    CHECK_EQ_U64(test, house_access_grant_level(target, 0, 100), 0);
    CHECK_EQ_U64(test, house_access_grant_level(NULL, 10, 100), 0);
    target->erased = true;
    CHECK_EQ_U64(test, house_access_grant_level(target, 10, 100), 0);
}

CTEST_SUITE("house_access_case",
            {"owner_may_do_every_action_on_a_live_case", t_owner_may_do_every_action_on_a_live_case},
            {"owner_gets_not_found_for_an_erased_or_missing_case", t_owner_gets_not_found_for_an_erased_or_missing_case},
            {"untargeted_actions_ignore_an_erased_target", t_untargeted_actions_ignore_an_erased_target},
            {"unknown_actions_are_refused", t_unknown_actions_are_refused},
            {"staff_may_list_search_and_list_people", t_staff_may_list_search_and_list_people},
            {"staff_may_not_create_or_audit", t_staff_may_not_create_or_audit},
            {"bans_need_an_owner_or_the_door_role", t_bans_need_an_owner_or_the_door_role},
            {"hidden_case_answers_like_a_missing_one", t_hidden_case_answers_like_a_missing_one},
            {"view_grant_allows_get_and_media_get_only", t_view_grant_allows_get_and_media_get_only},
            {"contribute_grant_allows_entries_actions_and_attach", t_contribute_grant_allows_entries_actions_and_attach},
            {"grant_lasts_through_its_end_day", t_grant_lasts_through_its_end_day},
            {"grant_end_day_holds_at_the_extremes", t_grant_end_day_holds_at_the_extremes},
            {"grant_without_an_end_day_never_expires", t_grant_without_an_end_day_never_expires},
            {"unknown_grant_levels_give_nothing", t_unknown_grant_levels_give_nothing},
            {"highest_live_grant_wins", t_highest_live_grant_wins},
            {"grants_of_others_and_of_person_zero_give_nothing", t_grants_of_others_and_of_person_zero_give_nothing})
