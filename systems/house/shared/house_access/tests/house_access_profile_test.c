#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_access/tests/house_access_bench.h"

static const house_case_facts *links[2049];
static house_profile_facts profile;

static house_profile_facts *profile_linked(const house_case_facts *first, const house_case_facts *second) {
    memset(links, 0, sizeof links);
    links[0] = first;
    links[1] = second;
    profile.links = links;
    profile.link_count = 2;
    profile.erased = false;
    return &profile;
}

static void t_owner_sees_every_live_profile(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_profile_facts *seen = profile_linked(NULL, NULL);
    seen->link_count = 0;
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 13, seen), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 14, seen), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 18, seen), 1, 1));
}

static void t_erased_profile_is_not_found_for_owners_too(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    house_case_facts *target = house_bench_case(0, 5);
    house_bench_grant(target, 9, 2);
    house_profile_facts *erased = profile_linked(target, NULL);
    erased->erased = true;
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 13, erased), 3, 3));
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 14, erased), 3, 3));
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 18, erased), 3, 3));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, erased), 3, 3));
}

static void t_missing_profile_is_not_found_but_an_owner_may_create_it(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_caller staff = house_bench_staff(9);
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 13, NULL), 3, 3));
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 14, NULL), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_profile(&owner, 18, NULL), 3, 3));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, NULL), 3, 3));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 14, NULL), 3, 3));
}

static void t_grantee_sees_a_profile_linked_to_a_granted_case(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *hidden = house_bench_case(0, 5);
    house_case_facts *granted = house_bench_case(1, 6);
    house_bench_grant(granted, 9, 1);
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, profile_linked(hidden, granted)), 1, 1));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, profile_linked(granted, hidden)), 1, 1));
}

static void t_profile_linked_only_to_hidden_cases_is_not_found(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *hidden = house_bench_case(0, 5);
    house_case_facts *other = house_bench_case(1, 6);
    house_bench_grant(other, 10, 2);
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, profile_linked(hidden, other)), 3, 2));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, profile_linked(NULL, NULL)), 3, 2));
}

static void t_erased_or_expired_links_give_nothing(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *erased = house_bench_case(0, 5);
    house_case_facts *expired = house_bench_case(1, 6);
    house_bench_grant(erased, 9, 2);
    erased->erased = true;
    house_bench_grant_until(expired, 9, 2, 99);
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, profile_linked(erased, expired)), 3, 2));
    expired->grants[0].end_day = 100;
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, profile_linked(erased, expired)), 1, 1));
}

static void t_grantee_may_not_set_or_erase_a_profile(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *granted = house_bench_case(0, 5);
    house_case_facts *hidden = house_bench_case(1, 6);
    house_bench_grant(granted, 9, 2);
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 14, profile_linked(granted, NULL)), 2, 2));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 18, profile_linked(granted, NULL)), 2, 2));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 14, profile_linked(hidden, NULL)), 3, 2));
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 18, profile_linked(hidden, NULL)), 3, 2));
}

static void t_links_past_2048_are_ignored(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *granted = house_bench_case(0, 5);
    house_bench_grant(granted, 9, 1);
    house_profile_facts *far = profile_linked(NULL, NULL);
    links[2047] = granted;
    far->link_count = 2047;
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, far), 3, 2));
    far->link_count = 2048;
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, far), 1, 1));
    links[2047] = NULL;
    links[2048] = granted;
    far->link_count = 2049;
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, far), 3, 2));
    far->link_count = UINT32_MAX;
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, far), 3, 2));
}

static void t_missing_link_list_gives_nothing(ctest_t *test) {
    house_caller staff = house_bench_staff(9);
    house_case_facts *granted = house_bench_case(0, 5);
    house_bench_grant(granted, 9, 1);
    house_profile_facts *bare = profile_linked(granted, NULL);
    bare->links = NULL;
    CHECK(test, house_bench_is(house_bench_on_profile(&staff, 13, bare), 3, 2));
}

static void t_erase_targets_the_profile_when_one_is_named(ctest_t *test) {
    house_caller owner = house_bench_owner();
    house_case_facts *live = house_bench_case(0, 5);
    house_profile_facts *erased = profile_linked(NULL, NULL);
    erased->erased = true;
    house_case_ask ask = {.target = live, .profile = erased, .today = 100, .action = 18};
    CHECK(test, house_bench_is(house_access_case(&owner, &ask), 3, 3));
    ask.profile = NULL;
    CHECK(test, house_bench_is(house_access_case(&owner, &ask), 1, 1));
    ask.action = 3;
    ask.profile = erased;
    CHECK(test, house_bench_is(house_access_case(&owner, &ask), 1, 1));
}

CTEST_SUITE("house_access_profile",
            {"owner_sees_every_live_profile", t_owner_sees_every_live_profile},
            {"erased_profile_is_not_found_for_owners_too", t_erased_profile_is_not_found_for_owners_too},
            {"missing_profile_is_not_found_but_an_owner_may_create_it",
             t_missing_profile_is_not_found_but_an_owner_may_create_it},
            {"grantee_sees_a_profile_linked_to_a_granted_case", t_grantee_sees_a_profile_linked_to_a_granted_case},
            {"profile_linked_only_to_hidden_cases_is_not_found", t_profile_linked_only_to_hidden_cases_is_not_found},
            {"erased_or_expired_links_give_nothing", t_erased_or_expired_links_give_nothing},
            {"grantee_may_not_set_or_erase_a_profile", t_grantee_may_not_set_or_erase_a_profile},
            {"links_past_2048_are_ignored", t_links_past_2048_are_ignored},
            {"missing_link_list_gives_nothing", t_missing_link_list_gives_nothing},
            {"erase_targets_the_profile_when_one_is_named", t_erase_targets_the_profile_when_one_is_named})
