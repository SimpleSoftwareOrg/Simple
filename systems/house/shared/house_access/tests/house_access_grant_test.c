#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_access/tests/house_access_bench.h"

static house_case_facts *full_case(void) {
    house_case_facts *target = house_bench_case(0, 5);
    for (uint32_t person = 101; person <= 116; person++) house_bench_grant(target, person, 1);
    return target;
}

static house_verdict owner_grants(const house_case_facts *target, uint32_t person, uint8_t level) {
    house_caller owner = house_bench_owner();
    house_case_ask ask = {.target = target, .profile = NULL, .today = 100, .action = 15};
    ask.grant.person = person;
    ask.grant.level = level;
    return house_access_case(&owner, &ask);
}

static house_verdict owner_revokes(const house_case_facts *target, uint32_t person) {
    house_caller owner = house_bench_owner();
    house_case_ask ask = {.target = target, .profile = NULL, .today = 100, .action = 16};
    ask.grant.person = person;
    return house_access_case(&owner, &ask);
}

static void t_sixteenth_grant_is_read(ctest_t *test) {
    house_case_facts *target = full_case();
    house_caller sixteenth = house_bench_staff(116);
    CHECK_EQ_U64(test, target->grant_count, 16);
    CHECK_EQ_U64(test, house_access_grant_level(target, 116, 100), 1);
    CHECK(test, house_bench_is(house_bench_on_case(&sixteenth, 3, target, 100), 1, 1));
}

static void t_grants_past_the_count_are_ignored(ctest_t *test) {
    house_case_facts *target = full_case();
    target->grant_count = 15;
    CHECK_EQ_U64(test, house_access_grant_level(target, 115, 100), 1);
    CHECK_EQ_U64(test, house_access_grant_level(target, 116, 100), 0);
    target->grant_count = 0;
    CHECK_EQ_U64(test, house_access_grant_level(target, 101, 100), 0);
}

static void t_a_count_past_sixteen_reads_sixteen(ctest_t *test) {
    static const uint32_t counts[] = {17, 18, 1000, UINT32_MAX};
    house_case_facts *target = full_case();
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        target->grant_count = counts[index];
        CHECK_EQ_U64(test, house_access_grant_level(target, 116, 100), 1);
        CHECK_EQ_U64(test, house_access_grant_level(target, 117, 100), 0);
        CHECK_EQ_U64(test, house_access_grant_slot(target, 117), 16);
        CHECK_EQ_U64(test, house_access_grant_slot(target, 116), 15);
    }
}

static void t_grant_slot_finds_the_person_or_the_next_free(ctest_t *test) {
    house_case_facts *target = house_bench_case(0, 5);
    CHECK_EQ_U64(test, house_access_grant_slot(target, 9), 0);
    house_bench_grant(target, 3, 1);
    house_bench_grant(target, 4, 1);
    house_bench_grant(target, 9, 2);
    CHECK_EQ_U64(test, house_access_grant_slot(target, 9), 2);
    CHECK_EQ_U64(test, house_access_grant_slot(target, 3), 0);
    CHECK_EQ_U64(test, house_access_grant_slot(target, 12), 3);
    CHECK_EQ_U64(test, house_access_grant_slot(NULL, 12), 16);
}

static void t_full_case_has_no_slot_for_a_seventeenth_person(ctest_t *test) {
    house_case_facts *target = full_case();
    CHECK_EQ_U64(test, house_access_grant_slot(target, 117), 16);
    CHECK_EQ_U64(test, house_access_grant_slot(target, 101), 0);
    CHECK_EQ_U64(test, house_access_grant_slot(target, 116), 15);
    target->grant_count = 15;
    CHECK_EQ_U64(test, house_access_grant_slot(target, 117), 15);
}

static void t_owner_grant_to_a_seventeenth_person_is_full(ctest_t *test) {
    house_case_facts *target = full_case();
    CHECK(test, house_bench_is(owner_grants(target, 117, 1), 4, 2));
    CHECK(test, house_bench_is(owner_grants(target, 117, 2), 4, 2));
    target->grant_count = 15;
    CHECK(test, house_bench_is(owner_grants(target, 117, 1), 1, 1));
}

static void t_owner_regrant_on_a_full_case_is_allowed(ctest_t *test) {
    house_case_facts *target = full_case();
    CHECK(test, house_bench_is(owner_grants(target, 101, 2), 1, 1));
    CHECK(test, house_bench_is(owner_grants(target, 116, 2), 1, 1));
}

static void t_owner_grant_needs_a_person_and_a_known_level(ctest_t *test) {
    house_case_facts *target = house_bench_case(0, 5);
    CHECK(test, house_bench_is(owner_grants(target, 0, 1), 2, 2));
    CHECK(test, house_bench_is(owner_grants(target, 9, 0), 2, 2));
    CHECK(test, house_bench_is(owner_grants(target, 9, 3), 2, 2));
    CHECK(test, house_bench_is(owner_grants(target, 9, 255), 2, 2));
    CHECK(test, house_bench_is(owner_grants(target, 9, 1), 1, 1));
    CHECK(test, house_bench_is(owner_grants(target, 9, 2), 1, 1));
    CHECK(test, house_bench_is(owner_grants(target, UINT32_MAX, 2), 1, 1));
}

static void t_owner_revoke_needs_a_person(ctest_t *test) {
    house_case_facts *target = full_case();
    CHECK(test, house_bench_is(owner_revokes(target, 0), 2, 2));
    CHECK(test, house_bench_is(owner_revokes(target, 101), 1, 1));
    CHECK(test, house_bench_is(owner_revokes(target, 117), 1, 1));
    target->erased = true;
    CHECK(test, house_bench_is(owner_revokes(target, 101), 3, 3));
}

static void t_grant_to_an_erased_or_missing_case_is_not_found(ctest_t *test) {
    house_case_facts *target = house_bench_case(0, 5);
    target->erased = true;
    CHECK(test, house_bench_is(owner_grants(target, 9, 1), 3, 3));
    CHECK(test, house_bench_is(owner_grants(NULL, 9, 1), 3, 3));
}

CTEST_SUITE("house_access_grant",
            {"sixteenth_grant_is_read", t_sixteenth_grant_is_read},
            {"grants_past_the_count_are_ignored", t_grants_past_the_count_are_ignored},
            {"a_count_past_sixteen_reads_sixteen", t_a_count_past_sixteen_reads_sixteen},
            {"grant_slot_finds_the_person_or_the_next_free", t_grant_slot_finds_the_person_or_the_next_free},
            {"full_case_has_no_slot_for_a_seventeenth_person", t_full_case_has_no_slot_for_a_seventeenth_person},
            {"owner_grant_to_a_seventeenth_person_is_full", t_owner_grant_to_a_seventeenth_person_is_full},
            {"owner_regrant_on_a_full_case_is_allowed", t_owner_regrant_on_a_full_case_is_allowed},
            {"owner_grant_needs_a_person_and_a_known_level", t_owner_grant_needs_a_person_and_a_known_level},
            {"owner_revoke_needs_a_person", t_owner_revoke_needs_a_person},
            {"grant_to_an_erased_or_missing_case_is_not_found", t_grant_to_an_erased_or_missing_case_is_not_found})
