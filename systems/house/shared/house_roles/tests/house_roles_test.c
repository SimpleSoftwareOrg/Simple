#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_roles/tests/house_roles_bench.h"

static const char *const owner_emails[] = {"Owner@Example.com", "boss@example.com", "third@example.com", "four@example.com"};

static bool fresh(void) {
    return roles_bench_open();
}

static void t_the_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(house_roles_person), 160);
    CHECK_EQ_U64(test, sizeof(house_roles_book), 20760);
    CHECK_EQ_U64(test, HOUSE_ROLES_PEOPLE, 128);
    CHECK_EQ_U64(test, HOUSE_ROLES_OWNERS, 4);
    CHECK_EQ_U64(test, HOUSE_ROLES_TEXT, 64);
}

static void t_an_added_person_is_staff_until_an_owner_email_matches(ctest_t *test) {
    house_caller caller;
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(3, "Ana Example", "owner@example.com"), EVTEST_OK);
    caller = roles_bench_caller(3, CALL_CALLER_PERSON);
    CHECK_EQ_U64(test, caller.role, HOUSE_ROLE_STAFF);
    CHECK(test, caller.active);
    CHECK_EQ_U64(test, caller.person, 3);
    CHECK_EQ_U64(test, caller.caller_class, CALL_CALLER_PERSON);
    CHECK_EQ_I64(test, roles_bench_owners(2, owner_emails), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(3, CALL_CALLER_PERSON).role, HOUSE_ROLE_OWNER);
    CHECK_EQ_U64(test, roles_bench_book()->owner_count, 2);
}

static void t_an_email_change_or_a_removal_drops_the_owner_role(ctest_t *test) {
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_owners(1, owner_emails), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_added(5, "Bo Example", "OWNER@example.COM"), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(5, CALL_CALLER_PERSON).role, HOUSE_ROLE_OWNER);
    CHECK_EQ_I64(test, roles_bench_email(5, "bo@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(5, CALL_CALLER_PERSON).role, HOUSE_ROLE_STAFF);
    CHECK_EQ_I64(test, roles_bench_email(5, "owner@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(5, CALL_CALLER_PERSON).role, HOUSE_ROLE_OWNER);
    CHECK_EQ_I64(test, roles_bench_removed(5), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(5, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    CHECK(test, !roles_bench_caller(5, CALL_CALLER_PERSON).active);
}

static void t_an_unknown_or_out_of_range_person_has_no_role(ctest_t *test) {
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(128, "Last Example", "last@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_added(129, "Past Example", "past@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_added(0, "Zero Example", "zero@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(128, CALL_CALLER_PERSON).role, HOUSE_ROLE_STAFF);
    CHECK_EQ_U64(test, roles_bench_caller(129, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    CHECK_EQ_U64(test, roles_bench_caller(0, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    CHECK_EQ_U64(test, roles_bench_caller(7, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    CHECK_EQ_U64(test, roles_bench_book()->unapplied, 2);
}

static void t_the_class_is_passed_on_for_the_access_decision(ctest_t *test) {
    house_caller caller;
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(2, "Cy Example", "cy@example.com"), EVTEST_OK);
    caller = roles_bench_caller(2, CALL_CALLER_READER);
    CHECK_EQ_U64(test, caller.caller_class, CALL_CALLER_READER);
    CHECK_EQ_U64(test, caller.role, HOUSE_ROLE_STAFF);
    CHECK(test, !caller.door);
    CHECK_EQ_U64(test, house_roles_caller(NULL, NULL).role, HOUSE_ROLE_NONE);
}

static void t_names_follow_added_and_named(ctest_t *test) {
    core_str_t name;
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(4, "Di Example", "di@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_named(4, "Di Other"), EVTEST_OK);
    name = house_roles_name(roles_bench_book(), 4);
    CHECK_EQ_U64(test, name.len, 8);
    CHECK(test, memcmp(name.ptr, "Di Other", 8) == 0);
    CHECK_EQ_U64(test, house_roles_name(roles_bench_book(), 9).len, 0);
    CHECK_EQ_I64(test, roles_bench_named(9, "Later Example"), EVTEST_OK);
    CHECK_EQ_U64(test, house_roles_name(roles_bench_book(), 9).len, 13);
    CHECK_EQ_U64(test, roles_bench_caller(9, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    CHECK_EQ_I64(test, roles_bench_named(129, "Nobody"), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_book()->unapplied, 1);
}

static void t_an_older_fact_arriving_later_changes_nothing_newer(ctest_t *test) {
    CHECK(test, fresh());
    roles_bench_source(20);
    CHECK_EQ_I64(test, roles_bench_named(3, "New Name"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_removed(4), EVTEST_OK);
    roles_bench_source(10);
    CHECK_EQ_I64(test, roles_bench_added(3, "Old Name", "three@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_added(4, "Gone Example", "four@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_named(3, "Older Name"), EVTEST_OK);
    CHECK(test, memcmp(house_roles_name(roles_bench_book(), 3).ptr, "New Name", 8) == 0);
    CHECK_EQ_U64(test, roles_bench_caller(3, CALL_CALLER_PERSON).role, HOUSE_ROLE_STAFF);
    CHECK_EQ_U64(test, roles_bench_caller(4, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    CHECK(test, !house_roles_active(roles_bench_book(), 4));
    CHECK_EQ_U64(test, roles_bench_book()->unapplied, 0);
}

static void t_a_lower_number_loses_and_a_tie_goes_to_the_later_delivery(ctest_t *test) {
    static const char *const first[] = {"first@example.com"};
    static const char *const second[] = {"second@example.com"};
    CHECK(test, fresh());
    roles_bench_source(0);
    CHECK_EQ_I64(test, roles_bench_added(7, "Import Example", "first@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_owners(1, first), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_removed(7), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_added(7, "Import Again", "second@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_owners(1, second), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(7, CALL_CALLER_PERSON).role, HOUSE_ROLE_OWNER);
    roles_bench_source(1);
    CHECK_EQ_I64(test, roles_bench_removed(7), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_owners(1, second), EVTEST_OK);
    roles_bench_source(0);
    CHECK_EQ_I64(test, roles_bench_added(7, "Import Late", "second@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_owners(1, first), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(7, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    CHECK(test, memcmp(house_roles_name(roles_bench_book(), 7).ptr, "Import Late", 11) == 0);
    CHECK(test, memcmp(roles_bench_book()->owners[0], "second@example.com", 18) == 0);
}

static void t_texts_longer_than_64_bytes_are_not_applied(ctest_t *test) {
    char long_name[66];
    memset(long_name, 'n', 65);
    long_name[65] = 0;
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(1, long_name, "a@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(1, CALL_CALLER_PERSON).role, HOUSE_ROLE_NONE);
    long_name[64] = 0;
    CHECK_EQ_I64(test, roles_bench_added(1, long_name, "a@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(1, CALL_CALLER_PERSON).role, HOUSE_ROLE_STAFF);
    CHECK_EQ_U64(test, house_roles_name(roles_bench_book(), 1).len, 64);
}

static void t_a_bad_owner_list_is_not_applied_and_a_new_one_replaces_the_old(ctest_t *test) {
    static const char *const short_one[] = {"a@"};
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(6, "Ed Example", "boss@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_owners(4, owner_emails), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(6, CALL_CALLER_PERSON).role, HOUSE_ROLE_OWNER);
    CHECK_EQ_I64(test, roles_bench_owners(1, short_one), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_book()->owner_count, 4);
    CHECK_EQ_U64(test, roles_bench_book()->unapplied, 1);
    CHECK_EQ_I64(test, roles_bench_owners(1, owner_emails), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_caller(6, CALL_CALLER_PERSON).role, HOUSE_ROLE_STAFF);
    CHECK_EQ_I64(test, roles_bench_owners(0, owner_emails), EVTEST_OK);
    CHECK_EQ_U64(test, roles_bench_book()->owner_count, 0);
}

static uint32_t matches_of(const char *email, uint32_t *person) {
    return house_roles_by_email(roles_bench_book(), core_str_from_cstr(email), person);
}

static void t_an_email_names_one_active_person_or_nobody(ctest_t *test) {
    uint32_t person = 99;
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(3, "Ana Example", "ana@example.com"), EVTEST_OK);
    CHECK_EQ_I64(test, roles_bench_added(4, "Bo Example", "bo@example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, matches_of("ANA@example.com", &person), 1);
    CHECK_EQ_U64(test, person, 3);
    CHECK_EQ_U64(test, matches_of("ana@example.co", &person), 0);
    CHECK_EQ_U64(test, person, 0);
    CHECK_EQ_I64(test, roles_bench_email(4, "Ana@Example.com"), EVTEST_OK);
    CHECK_EQ_U64(test, matches_of("ana@example.com", &person), 2);
    CHECK_EQ_U64(test, person, 0);
    CHECK_EQ_I64(test, roles_bench_removed(3), EVTEST_OK);
    CHECK_EQ_U64(test, matches_of("ana@example.com", &person), 1);
    CHECK_EQ_U64(test, person, 4);
}

static void t_an_empty_email_never_names_a_person_without_one(ctest_t *test) {
    uint32_t person = 99;
    CHECK(test, fresh());
    CHECK_EQ_I64(test, roles_bench_added(3, "Ana Example", ""), EVTEST_OK);
    CHECK_EQ_U64(test, matches_of("", &person), 0);
    CHECK_EQ_U64(test, person, 0);
}

CTEST_SUITE("house_roles", {"an_email_names_one_active_person_or_nobody", t_an_email_names_one_active_person_or_nobody},
            {"an_empty_email_never_names_a_person_without_one", t_an_empty_email_never_names_a_person_without_one},
            {"the_sizes_are_pinned", t_the_sizes_are_pinned},
            {"an_added_person_is_staff_until_an_owner_email_matches", t_an_added_person_is_staff_until_an_owner_email_matches},
            {"an_email_change_or_a_removal_drops_the_owner_role", t_an_email_change_or_a_removal_drops_the_owner_role},
            {"an_unknown_or_out_of_range_person_has_no_role", t_an_unknown_or_out_of_range_person_has_no_role},
            {"the_class_is_passed_on_for_the_access_decision", t_the_class_is_passed_on_for_the_access_decision},
            {"names_follow_added_and_named", t_names_follow_added_and_named},
            {"an_older_fact_arriving_later_changes_nothing_newer", t_an_older_fact_arriving_later_changes_nothing_newer},
            {"a_lower_number_loses_and_a_tie_goes_to_the_later_delivery", t_a_lower_number_loses_and_a_tie_goes_to_the_later_delivery},
            {"texts_longer_than_64_bytes_are_not_applied", t_texts_longer_than_64_bytes_are_not_applied},
            {"a_bad_owner_list_is_not_applied_and_a_new_one_replaces_the_old",
             t_a_bad_owner_list_is_not_applied_and_a_new_one_replaces_the_old})
