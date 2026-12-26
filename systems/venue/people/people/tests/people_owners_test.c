#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static const char *const boss[] = {"boss@example.com"};

static bool not_owner(uint8_t request, uint16_t tool, uint8_t name_given, uint8_t email_given) {
    bench_rejection rejection = {.person = 0, .holder = 0, .request = request, .reason = 8};
    bench_result result = {.tool = tool, .outcome = 4, .reason = 8, .name_given = name_given, .email_given = email_given};
    return people_bench_count() == 2 && people_bench_rejected(0, &rejection) && people_bench_answered(1, &result, NULL);
}

static bool added_as(uint32_t person, const char *name, const char *email) {
    bench_result result = {.person = person, .tool = PEOPLE_TOOL_ADD, .outcome = PEOPLE_OUTCOME_CHANGED};
    return people_bench_count() == 2 && people_bench_added(0, person, name, email) && people_bench_answered(1, &result, NULL);
}

static bool open_with_boss_and_staff(void) {
    if (!people_bench_open()) return false;
    if (people_bench_person("Boss Example", "boss@example.com") != 1u) return false;
    if (people_bench_person("Staff Example", "staff@example.com") != 2u) return false;
    return people_bench_seed_owners(boss, 1) == EVTEST_OK;
}

static bool all_three_refused(void) {
    bool refused;
    if (people_bench_add("New Example", "new@example.com", false) != EVTEST_OK) return false;
    refused = not_owner(1, PEOPLE_TOOL_ADD, 0, 0);
    if (people_bench_update(2, "Renamed", NULL, false) != EVTEST_OK) return false;
    refused = refused && not_owner(2, PEOPLE_TOOL_UPDATE, 1, 0);
    if (people_bench_remove(2, false) != EVTEST_OK) return false;
    return refused && not_owner(3, PEOPLE_TOOL_REMOVE, 0, 0);
}

static void t_an_owner_may_add_update_and_remove(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    CHECK_EQ_I64(test, people_bench_add("New Example", "new@example.com", false), EVTEST_OK);
    CHECK(test, added_as(3, "New Example", "new@example.com"));
    CHECK_EQ_I64(test, people_bench_update(2, "Renamed", NULL, false), EVTEST_OK);
    CHECK(test, people_bench_named(0, 2, "Renamed"));
    CHECK_EQ_I64(test, people_bench_remove(2, false), EVTEST_OK);
    CHECK(test, people_bench_removed_fact(0, 2));
}

static void t_a_removed_only_owner_signs_in_again_as_owner(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_drop(1);
    CHECK_EQ_I64(test, people_bench_ask("BOSS@example.com", "boss", true), EVTEST_OK);
    CHECK(test, people_bench_added(0, 3, "boss", "BOSS@example.com"));
    CHECK(test, people_bench_known(1, people_bench_conn(), 3, "BOSS@example.com"));
    people_bench_caller(3, CALL_CALLER_PERSON);
    CHECK_EQ_I64(test, people_bench_add("New Example", "new@example.com", false), EVTEST_OK);
    CHECK(test, added_as(4, "New Example", "new@example.com"));
}

static void t_a_removed_person_of_the_staff_stays_out(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_drop(2);
    CHECK_EQ_I64(test, people_bench_ask("staff@example.com", "staff", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_refused(0, "staff@example.com", CALLER_NOT_ADDED));
    CHECK_EQ_U64(test, people_bench_people()->n_people, 2);
}

static void t_staff_is_refused_not_owner(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_caller(2, CALL_CALLER_PERSON);
    CHECK(test, all_three_refused());
}

static void t_the_reader_and_the_log_are_refused_with_an_owners_person(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_caller(1, 2);
    CHECK(test, all_three_refused());
    people_bench_caller(1, 3);
    CHECK(test, all_three_refused());
}

static void t_a_removed_owner_is_refused(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_drop(1);
    CHECK(test, all_three_refused());
}

static void t_a_caller_outside_the_list_is_refused(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_caller(0, CALL_CALLER_PERSON);
    CHECK(test, all_three_refused());
    people_bench_caller(3, CALL_CALLER_PERSON);
    CHECK(test, all_three_refused());
    people_bench_caller(UINT32_MAX, CALL_CALLER_PERSON);
    CHECK(test, all_three_refused());
}

static void t_the_owner_email_matches_with_ascii_case_ignored(ctest_t *test) {
    static const char *const shouted[] = {"BOSS@Example.COM"};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Boss Example", "boss@example.com"), 1);
    CHECK_EQ_I64(test, people_bench_seed_owners(shouted, 1), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_add("New Example", "new@example.com", false), EVTEST_OK);
    CHECK(test, added_as(2, "New Example", "new@example.com"));
}

static void t_a_near_email_is_not_the_owners(ctest_t *test) {
    static const char *const near[] = {"boss@example.co", "oss@example.com", "boss@examplf.com"};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Boss Example", "boss@example.com"), 1);
    CHECK_EQ_I64(test, people_bench_seed_owners(near, 3), EVTEST_OK);
    CHECK(test, all_three_refused());
}

static void t_an_empty_list_keeps_the_old_behaviour(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Staff Example", "staff@example.com"), 1);
    people_bench_caller(UINT32_MAX, 3);
    CHECK_EQ_I64(test, people_bench_add("New Example", "new@example.com", false), EVTEST_OK);
    CHECK(test, added_as(2, "New Example", "new@example.com"));
    CHECK_EQ_I64(test, people_bench_seed_owners(boss, 1), EVTEST_OK);
    CHECK(test, all_three_refused());
    CHECK_EQ_I64(test, people_bench_seed_owners(boss, 0), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_owners()->count, 0);
    CHECK_EQ_I64(test, people_bench_add("New Example", "new@example.com", false), EVTEST_OK);
    CHECK(test, added_as(2, "New Example", "new@example.com"));
}

static void t_an_owner_whose_email_changes_loses_the_right(ctest_t *test) {
    people_email_set set = {.person = 1, .email_bytes = 17};
    CHECK(test, open_with_boss_and_staff());
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_EMAIL_SET, &set, sizeof set, "other@example.com"), EVTEST_OK);
    CHECK(test, all_three_refused());
    set.email_bytes = 16;
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_EMAIL_SET, &set, sizeof set, "boss@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_remove(2, false), EVTEST_OK);
    CHECK(test, people_bench_removed_fact(0, 2));
}

static void t_a_seeded_email_nobody_holds_yet_opens_to_its_holder_only(ctest_t *test) {
    static const char *const future[] = {"future@example.com"};
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Staff Example", "staff@example.com"), 1);
    CHECK_EQ_I64(test, people_bench_seed_owners(future, 1), EVTEST_OK);
    people_bench_caller(2, CALL_CALLER_PERSON);
    CHECK(test, all_three_refused());
    CHECK_EQ_U64(test, people_bench_person("Future Example", "Future@example.com"), 2);
    CHECK_EQ_I64(test, people_bench_remove(1, false), EVTEST_OK);
    CHECK(test, people_bench_removed_fact(0, 1));
}

static void t_the_owner_check_comes_before_every_other_check(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_caller(2, CALL_CALLER_PERSON);
    CHECK_EQ_I64(test, people_bench_update(2, NULL, NULL, false), EVTEST_OK);
    CHECK(test, not_owner(2, PEOPLE_TOOL_UPDATE, 0, 0));
    CHECK_EQ_I64(test, people_bench_remove(99, false), EVTEST_OK);
    CHECK(test, not_owner(3, PEOPLE_TOOL_REMOVE, 0, 0));
    CHECK_EQ_I64(test, people_bench_add("", "", false), EVTEST_OK);
    CHECK(test, not_owner(1, PEOPLE_TOOL_ADD, 0, 0));
    CHECK_EQ_I64(test, people_bench_add("Staff Twin", "staff@example.com", false), EVTEST_OK);
    CHECK(test, not_owner(1, PEOPLE_TOOL_ADD, 0, 0));
}

static void t_sign_in_still_enrols_a_new_person(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_caller(2, CALL_CALLER_PERSON);
    CHECK_EQ_I64(test, people_bench_ask("guest@example.com", "Guest Example", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, people_bench_added(0, 3, "Guest Example", "guest@example.com"));
    CHECK(test, people_bench_known(1, people_bench_conn(), 3, "guest@example.com"));
}

static void t_a_refusal_is_folded_as_any_other_rejection(ctest_t *test) {
    CHECK(test, open_with_boss_and_staff());
    people_bench_caller(2, CALL_CALLER_PERSON);
    CHECK_EQ_I64(test, people_bench_add("New Example", "new@example.com", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_people()->n_people, 2);
    CHECK_EQ_U64(test, people_bench_people()->n_rejected, 1);
}

static void t_a_worker_with_an_owners_person_is_no_owner(ctest_t *test) {
    call_ticket ticket = {.person = 1, .caller = CALL_CALLER_PERSON};
    CHECK(test, open_with_boss_and_staff());
    CHECK(test, people_owner_is(people_bench_owners(), people_bench_people(), &ticket));
    for (uint8_t caller = 4; caller <= 5; caller++) {
        ticket.caller = caller;
        CHECK(test, !people_owner_is(people_bench_owners(), people_bench_people(), &ticket));
    }
}

CTEST_SUITE("people_owners",
            {"an_owner_may_add_update_and_remove", t_an_owner_may_add_update_and_remove},
            {"a_removed_only_owner_signs_in_again_as_owner", t_a_removed_only_owner_signs_in_again_as_owner},
            {"a_removed_person_of_the_staff_stays_out", t_a_removed_person_of_the_staff_stays_out},
            {"staff_is_refused_not_owner", t_staff_is_refused_not_owner},
            {"the_reader_and_the_log_are_refused_with_an_owners_person", t_the_reader_and_the_log_are_refused_with_an_owners_person},
            {"a_removed_owner_is_refused", t_a_removed_owner_is_refused},
            {"a_caller_outside_the_list_is_refused", t_a_caller_outside_the_list_is_refused},
            {"the_owner_email_matches_with_ascii_case_ignored", t_the_owner_email_matches_with_ascii_case_ignored},
            {"a_near_email_is_not_the_owners", t_a_near_email_is_not_the_owners},
            {"an_empty_list_keeps_the_old_behaviour", t_an_empty_list_keeps_the_old_behaviour},
            {"an_owner_whose_email_changes_loses_the_right", t_an_owner_whose_email_changes_loses_the_right},
            {"a_seeded_email_nobody_holds_yet_opens_to_its_holder_only",
             t_a_seeded_email_nobody_holds_yet_opens_to_its_holder_only},
            {"the_owner_check_comes_before_every_other_check", t_the_owner_check_comes_before_every_other_check},
            {"sign_in_still_enrols_a_new_person", t_sign_in_still_enrols_a_new_person},
            {"a_refusal_is_folded_as_any_other_rejection", t_a_refusal_is_folded_as_any_other_rejection},
            {"a_worker_with_an_owners_person_is_no_owner", t_a_worker_with_an_owners_person_is_no_owner})
