#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_keys/tests/chan_keys_bench.h"

static chan_keys_bench owner_bench;

static uint32_t chan_keys_owner_named(const char *email) {
    return chan_keys_owner_of(chan_keys_bench_owners(), core_str_from_cstr(email));
}

static void t_chan_keys_owner_is_found_by_email_in_any_letter_case(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&owner_bench));
    chan_keys_bench_seed_people();
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example"), 1);
    CHECK_EQ_U64(test, chan_keys_owner_named("SECOND@Club.Example"), 3);
}

static void t_chan_keys_owner_is_nobody_for_staff_strangers_and_parts(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&owner_bench));
    chan_keys_bench_seed_people();
    CHECK_EQ_U64(test, chan_keys_owner_named("staff@club.example"), 0);
    CHECK_EQ_U64(test, chan_keys_owner_named("nobody@club.example"), 0);
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.exampl"), 0);
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example "), 0);
    CHECK_EQ_U64(test, chan_keys_owner_named(""), 0);
    CHECK_EQ_U64(test, chan_keys_owner_of(chan_keys_bench_owners(), (core_str_t){NULL, 18}), 0);
    CHECK_EQ_U64(test, chan_keys_owner_of(NULL, core_str_from_cstr("first@club.example")), 0);
}

static void t_chan_keys_owner_is_nobody_until_person_and_owner_list_are_known(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&owner_bench));
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example"), 0);
    chan_keys_bench_add_person(1u, "first@club.example");
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example"), 0);
    chan_keys_bench_seed_owners("first@club.example", "second@club.example");
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example"), 1);
    CHECK_EQ_U64(test, chan_keys_owner_named("second@club.example"), 0);
}

static void t_chan_keys_owner_is_nobody_after_the_person_is_removed(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&owner_bench));
    chan_keys_bench_seed_people();
    chan_keys_bench_remove_person(1u);
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example"), 0);
}

static void t_chan_keys_owner_is_nobody_when_two_people_hold_the_email(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&owner_bench));
    chan_keys_bench_seed_people();
    chan_keys_bench_add_person(9u, "First@club.example");
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example"), 0);
    chan_keys_bench_remove_person(9u);
    CHECK_EQ_U64(test, chan_keys_owner_named("first@club.example"), 1);
}

CTEST_SUITE("chan_keys_owner",
            {"is_found_by_email_in_any_letter_case", t_chan_keys_owner_is_found_by_email_in_any_letter_case},
            {"is_nobody_for_staff_strangers_and_parts", t_chan_keys_owner_is_nobody_for_staff_strangers_and_parts},
            {"is_nobody_until_person_and_owner_list_are_known",
             t_chan_keys_owner_is_nobody_until_person_and_owner_list_are_known},
            {"is_nobody_after_the_person_is_removed", t_chan_keys_owner_is_nobody_after_the_person_is_removed},
            {"is_nobody_when_two_people_hold_the_email", t_chan_keys_owner_is_nobody_when_two_people_hold_the_email})
