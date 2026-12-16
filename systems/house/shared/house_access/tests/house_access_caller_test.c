#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_access/tests/house_access_bench.h"

static const house_article_facts staff_article = {.access = 1};
static const house_media_facts staff_media = {.scope_case = NULL, .scope = 1};

static void check_cases_shut(ctest_t *test, const house_caller *caller) {
    const house_case_facts *target = house_bench_case(0, 5);
    for (uint8_t action = 1; action <= 21; action++) {
        CHECK(test, house_bench_is(house_bench_on_case(caller, action, target, 100), 2, 2));
        CHECK(test, house_bench_is(house_bench_on_case(caller, action, NULL, 100), 2, 2));
    }
}

static void check_shut_out(ctest_t *test, const house_caller *caller) {
    const house_case_facts *target = house_bench_case(0, 5);
    check_cases_shut(test, caller);
    for (uint8_t action = 1; action <= 13; action++) {
        CHECK(test, house_bench_is(house_bench_knowhow(caller, action, &staff_article), 2, 2));
        CHECK(test, house_bench_is(house_bench_knowhow(caller, action, NULL), 2, 2));
    }
    CHECK(test, house_bench_is(house_bench_get_media(caller, &staff_media), 2, 2));
    CHECK(test, house_bench_is(house_bench_get_media(caller, NULL), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(caller, &staff_media, 1, target), 2, 2));
    CHECK(test, house_bench_is(house_bench_attach(caller, &staff_media, 2, NULL), 2, 2));
}

static void t_case_action_values_are_fixed(ctest_t *test) {
    static const int64_t values[] = {HOUSE_CASE_LIST, HOUSE_CASE_SEARCH, HOUSE_CASE_GET, HOUSE_CASE_CREATE,
                                     HOUSE_CASE_UPDATE, HOUSE_CASE_ADD_ENTRY, HOUSE_CASE_ADD_ACTION,
                                     HOUSE_CASE_COMPLETE_ACTION, HOUSE_CASE_SET_OUTCOME, HOUSE_CASE_BANS,
                                     HOUSE_CASE_EXPORT, HOUSE_CASE_PEOPLE, HOUSE_CASE_PERSON, HOUSE_CASE_SET_PERSON,
                                     HOUSE_CASE_GRANT, HOUSE_CASE_REVOKE, HOUSE_CASE_AUDIT, HOUSE_CASE_ERASE,
                                     HOUSE_CASE_MEDIA_GET, HOUSE_CASE_MEDIA_ATTACH, HOUSE_CASE_MEDIA_ORIGINAL};
    for (int64_t index = 0; index < 21; index++) CHECK_EQ_I64(test, values[index], index + 1);
}

static void t_knowhow_action_values_are_fixed(ctest_t *test) {
    static const int64_t values[] = {HOUSE_KNOWHOW_LIST, HOUSE_KNOWHOW_SEARCH, HOUSE_KNOWHOW_GET,
                                     HOUSE_KNOWHOW_HISTORY, HOUSE_KNOWHOW_READ, HOUSE_KNOWHOW_CREATE,
                                     HOUSE_KNOWHOW_UPDATE, HOUSE_KNOWHOW_ATTACH, HOUSE_KNOWHOW_LINK,
                                     HOUSE_KNOWHOW_ARCHIVE, HOUSE_KNOWHOW_RESTORE, HOUSE_KNOWHOW_CHECK,
                                     HOUSE_KNOWHOW_REQUIRE};
    for (int64_t index = 0; index < 13; index++) CHECK_EQ_I64(test, values[index], index + 1);
}

static void t_class_role_scope_and_answer_values_are_fixed(ctest_t *test) {
    static const int64_t values[] = {HOUSE_CALLER_PERSON, HOUSE_CALLER_SERVICE_READER, HOUSE_CALLER_LOG_MODE,
                                     HOUSE_ROLE_NONE, HOUSE_ROLE_STAFF, HOUSE_ROLE_OWNER,
                                     HOUSE_ALLOWED, HOUSE_REFUSED, HOUSE_NOT_FOUND, HOUSE_FULL,
                                     HOUSE_GRANT_VIEW, HOUSE_GRANT_CONTRIBUTE,
                                     HOUSE_MEDIA_STAFF, HOUSE_MEDIA_OWNERS, HOUSE_MEDIA_CASE, HOUSE_MEDIA_DOOR,
                                     HOUSE_INTO_CASE, HOUSE_INTO_KNOWHOW, HOUSE_ARTICLE_STAFF, HOUSE_ARTICLE_OWNERS,
                                     HOUSE_GRANTS_MAX, HOUSE_PROFILE_LINKS_MAX};
    static const int64_t expected[] = {1, 2, 3, 0, 1, 2, 1, 2, 3, 4, 1, 2, 1, 2, 3, 4, 1, 2, 1, 2, 16, 2048};
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        CHECK_EQ_I64(test, values[index], expected[index]);
    }
}

static void t_service_reader_gets_nothing_even_as_owner(ctest_t *test) {
    house_caller caller = house_bench_owner();
    caller.caller_class = 2;
    caller.door = true;
    check_shut_out(test, &caller);
}

static void t_log_mode_gets_nothing_even_as_owner(ctest_t *test) {
    house_caller caller = house_bench_owner();
    caller.caller_class = 3;
    check_shut_out(test, &caller);
}

static void t_unknown_caller_classes_get_nothing(ctest_t *test) {
    static const uint8_t classes[] = {0, 4, 255};
    house_caller caller = house_bench_owner();
    for (size_t index = 0; index < sizeof classes; index++) {
        caller.caller_class = classes[index];
        check_shut_out(test, &caller);
    }
}

static void t_person_zero_gets_nothing(ctest_t *test) {
    house_caller caller = house_bench_owner();
    caller.person = 0;
    check_shut_out(test, &caller);
    caller = house_bench_staff(0);
    check_shut_out(test, &caller);
}

static void t_inactive_person_gets_nothing(ctest_t *test) {
    house_caller caller = house_bench_owner();
    caller.active = false;
    check_shut_out(test, &caller);
    caller = house_bench_staff(9);
    caller.active = false;
    caller.door = true;
    check_shut_out(test, &caller);
}

static void t_person_without_a_role_gets_nothing(ctest_t *test) {
    static const uint8_t roles[] = {0, 3, 255};
    house_caller caller = house_bench_staff(9);
    caller.door = true;
    for (size_t index = 0; index < sizeof roles; index++) {
        caller.role = roles[index];
        check_shut_out(test, &caller);
    }
}

static void t_shut_out_grantee_is_refused_on_their_own_case(ctest_t *test) {
    house_case_facts *target = house_bench_case(1, 6);
    house_caller caller = house_bench_staff(9);
    house_bench_grant(target, 9, 2);
    CHECK(test, house_bench_is(house_bench_on_case(&caller, 3, target, 100), 1, 1));
    caller.caller_class = 2;
    CHECK(test, house_bench_is(house_bench_on_case(&caller, 3, target, 100), 2, 2));
    caller.caller_class = 1;
    caller.active = false;
    CHECK(test, house_bench_is(house_bench_on_case(&caller, 3, target, 100), 2, 2));
}

static void t_missing_caller_or_ask_is_refused(ctest_t *test) {
    house_caller caller = house_bench_owner();
    CHECK(test, house_bench_is(house_access_case(NULL, NULL), 2, 2));
    CHECK(test, house_bench_is(house_access_case(&caller, NULL), 2, 2));
    CHECK(test, house_bench_is(house_access_media_get(&caller, NULL), 2, 2));
    CHECK(test, house_bench_is(house_access_media_attach(&caller, NULL), 2, 2));
    CHECK(test, house_bench_is(house_access_knowhow(&caller, NULL), 2, 2));
    CHECK(test, house_bench_is(house_bench_on_case(NULL, 1, NULL, 100), 2, 2));
    CHECK(test, house_bench_is(house_bench_get_media(NULL, &staff_media), 2, 2));
    CHECK(test, house_bench_is(house_bench_knowhow(NULL, 1, NULL), 2, 2));
}

CTEST_SUITE("house_access_caller",
            {"case_action_values_are_fixed", t_case_action_values_are_fixed},
            {"knowhow_action_values_are_fixed", t_knowhow_action_values_are_fixed},
            {"class_role_scope_and_answer_values_are_fixed", t_class_role_scope_and_answer_values_are_fixed},
            {"service_reader_gets_nothing_even_as_owner", t_service_reader_gets_nothing_even_as_owner},
            {"log_mode_gets_nothing_even_as_owner", t_log_mode_gets_nothing_even_as_owner},
            {"unknown_caller_classes_get_nothing", t_unknown_caller_classes_get_nothing},
            {"person_zero_gets_nothing", t_person_zero_gets_nothing},
            {"inactive_person_gets_nothing", t_inactive_person_gets_nothing},
            {"person_without_a_role_gets_nothing", t_person_without_a_role_gets_nothing},
            {"shut_out_grantee_is_refused_on_their_own_case", t_shut_out_grantee_is_refused_on_their_own_case},
            {"missing_caller_or_ask_is_refused", t_missing_caller_or_ask_is_refused})
