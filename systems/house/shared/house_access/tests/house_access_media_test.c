#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_access/tests/house_access_bench.h"

static house_media_facts media_of(uint8_t scope, const house_case_facts *scope_case) {
    house_media_facts media = {.scope_case = scope_case, .scope = scope};
    return media;
}

static void t_staff_scope_media_is_for_staff_and_owners(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    house_media_facts media = media_of(1, NULL);
    CHECK(test, house_bench_is(house_bench_get_media(&owner, &media), 1, 1));
    CHECK(test, house_bench_is(house_bench_get_media(&staff, &media), 1, 1));
}

static void t_owners_scope_media_is_not_found_for_staff(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    house_media_facts media = media_of(2, NULL);
    CHECK(test, house_bench_is(house_bench_get_media(&owner, &media), 1, 1));
    CHECK(test, house_bench_is(house_bench_get_media(&staff, &media), 3, 2));
}

static void t_door_media_is_for_any_staff_without_the_door_role(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    house_media_facts media = media_of(4, NULL);
    CHECK(test, house_bench_is(house_bench_get_media(&staff, &media), 1, 1));
    staff.door = true;
    CHECK(test, house_bench_is(house_bench_get_media(&staff, &media), 1, 1));
    CHECK(test, house_bench_is(house_bench_get_media(&owner, &media), 1, 1));
}

static void t_case_media_follows_the_case_grants(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller viewer = house_bench_staff(9);
    house_caller stranger = house_bench_staff(10);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant_until(target, 9, 1, 100);
    house_media_facts media = media_of(3, target);
    CHECK(test, house_bench_is(house_bench_get_media(&owner, &media), 1, 1));
    CHECK(test, house_bench_is(house_bench_get_media(&viewer, &media), 1, 1));
    CHECK(test, house_bench_is(house_bench_get_media(&stranger, &media), 3, 2));
    target->grants[0].end_day = 99;
    CHECK(test, house_bench_is(house_bench_get_media(&viewer, &media), 3, 2));
}

static void t_media_of_an_erased_or_missing_case_is_not_found_for_owners_too(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller viewer = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 2);
    target->erased = true;
    house_media_facts erased = media_of(3, target);
    house_media_facts orphan = media_of(3, NULL);
    CHECK(test, house_bench_is(house_bench_get_media(&owner, &erased), 3, 3));
    CHECK(test, house_bench_is(house_bench_get_media(&viewer, &erased), 3, 3));
    CHECK(test, house_bench_is(house_bench_get_media(&owner, &orphan), 3, 3));
}

static void t_missing_media_is_not_found(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    CHECK(test, house_bench_is(house_bench_get_media(&owner, NULL), 3, 3));
    CHECK(test, house_bench_is(house_bench_get_media(&staff, NULL), 3, 3));
    CHECK(test, house_bench_is(house_bench_attach(&owner, NULL, 1, house_bench_case(0, 5)), 3, 3));
}

static void t_unknown_media_scopes_are_refused(ctest_t *test) {
    static const uint8_t scopes[] = {0, 5, 6, 255};
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    for (size_t index = 0; index < sizeof scopes; index++) {
        house_media_facts media = media_of(scopes[index], NULL);
        CHECK(test, house_bench_is(house_bench_get_media(&owner, &media), 2, 2));
        CHECK(test, house_bench_is(house_bench_get_media(&staff, &media), 2, 2));
        CHECK(test, house_bench_is(house_bench_attach(&owner, &media, 1, house_bench_case(0, 5)), 2, 2));
        CHECK(test, house_bench_is(house_bench_attach(&owner, &media, 2, NULL), 2, 2));
    }
}

static void t_contributor_attaches_media_of_the_same_case_only(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_case_facts *other = house_bench_case(1, 6);
    house_bench_grant(target, 9, 2);
    house_bench_grant(other, 9, 2);
    house_media_facts same = media_of(3, target);
    house_media_facts foreign = media_of(3, other);
    house_media_facts shared = media_of(1, NULL);
    house_media_facts door = media_of(4, NULL);
    CHECK(test, house_bench_is(house_bench_attach(&staff, &same, 1, target), 1, 1));
    CHECK(test, house_bench_is(house_bench_attach(&staff, &foreign, 1, target), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(&staff, &shared, 1, target), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(&staff, &door, 1, target), 2, 2));
    other->case_id = 5;
    CHECK(test, house_bench_is(house_bench_attach(&staff, &foreign, 1, target), 1, 1));
}

static void t_viewer_may_not_attach_media(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 1);
    house_media_facts same = media_of(3, target);
    CHECK(test, house_bench_is(house_bench_get_media(&staff, &same), 1, 1));
    CHECK(test, house_bench_is(house_bench_attach(&staff, &same, 1, target), 2, 2));
}

static void t_attach_into_a_hidden_erased_or_missing_case_is_not_found(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_caller owner = house_bench_owner();
    house_case_facts *granted = house_bench_case(0, 5);
    house_case_facts *hidden = house_bench_case(1, 6);
    house_bench_grant(granted, 9, 2);
    house_media_facts media = media_of(3, granted);
    CHECK(test, house_bench_is(house_bench_attach(&staff, &media, 1, hidden), 3, 2));
    CHECK(test, house_bench_is(house_bench_attach(&staff, &media, 1, NULL), 3, 3));
    CHECK(test, house_bench_is(house_bench_attach(&owner, &media, 1, NULL), 3, 3));
    hidden->erased = true;
    CHECK(test, house_bench_is(house_bench_attach(&owner, &media, 1, hidden), 3, 3));
}

static void t_owner_attaches_any_visible_media_to_a_case(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_case_facts *target = house_bench_case(0, 5);
    house_case_facts *other = house_bench_case(1, 6);
    house_media_facts moved = media_of(3, other);
    house_media_facts private = media_of(2, NULL);
    house_media_facts door = media_of(4, NULL);
    CHECK(test, house_bench_is(house_bench_attach(&owner, &moved, 1, target), 1, 1));
    CHECK(test, house_bench_is(house_bench_attach(&owner, &private, 1, target), 1, 1));
    CHECK(test, house_bench_is(house_bench_attach(&owner, &door, 1, target), 1, 1));
}

static void t_knowhow_never_takes_case_or_door_media(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_case_facts *target = house_bench_case(0, 5);
    house_media_facts case_media = media_of(3, target);
    house_media_facts door = media_of(4, NULL);
    house_media_facts shared = media_of(1, NULL);
    house_media_facts private = media_of(2, NULL);
    CHECK(test, house_bench_is(house_bench_attach(&owner, &case_media, 2, NULL), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(&owner, &door, 2, NULL), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(&owner, &shared, 2, NULL), 1, 1));
    CHECK(test, house_bench_is(house_bench_attach(&owner, &private, 2, NULL), 1, 1));
}

static void t_staff_may_not_attach_into_knowhow(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 2);
    house_media_facts shared = media_of(1, NULL);
    house_media_facts case_media = media_of(3, target);
    house_media_facts private = media_of(2, NULL);
    CHECK(test, house_bench_is(house_bench_attach(&staff, &shared, 2, NULL), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(&staff, &case_media, 2, NULL), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(&staff, &private, 2, NULL), 3, 2));
}

static void t_unknown_destination_kinds_are_refused(ctest_t *test) {
    static const uint8_t kinds[] = {0, 3, 255};
    house_caller owner = house_bench_owner();
    house_media_facts shared = media_of(1, NULL);
    for (size_t index = 0; index < sizeof kinds; index++) {
        CHECK(test, house_bench_is(house_bench_attach(&owner, &shared, kinds[index], house_bench_case(0, 5)), 2, 2));
        CHECK(test, house_bench_is(house_bench_attach(&owner, NULL, kinds[index], NULL), 2, 2));
    }
}

CTEST_SUITE("house_access_media",
            {"staff_scope_media_is_for_staff_and_owners", t_staff_scope_media_is_for_staff_and_owners},
            {"owners_scope_media_is_not_found_for_staff", t_owners_scope_media_is_not_found_for_staff},
            {"door_media_is_for_any_staff_without_the_door_role", t_door_media_is_for_any_staff_without_the_door_role},
            {"case_media_follows_the_case_grants", t_case_media_follows_the_case_grants},
            {"media_of_an_erased_or_missing_case_is_not_found_for_owners_too",
             t_media_of_an_erased_or_missing_case_is_not_found_for_owners_too},
            {"missing_media_is_not_found", t_missing_media_is_not_found},
            {"unknown_media_scopes_are_refused", t_unknown_media_scopes_are_refused},
            {"contributor_attaches_media_of_the_same_case_only", t_contributor_attaches_media_of_the_same_case_only},
            {"viewer_may_not_attach_media", t_viewer_may_not_attach_media},
            {"attach_into_a_hidden_erased_or_missing_case_is_not_found",
             t_attach_into_a_hidden_erased_or_missing_case_is_not_found},
            {"owner_attaches_any_visible_media_to_a_case", t_owner_attaches_any_visible_media_to_a_case},
            {"knowhow_never_takes_case_or_door_media", t_knowhow_never_takes_case_or_door_media},
            {"staff_may_not_attach_into_knowhow", t_staff_may_not_attach_into_knowhow},
            {"unknown_destination_kinds_are_refused", t_unknown_destination_kinds_are_refused})
