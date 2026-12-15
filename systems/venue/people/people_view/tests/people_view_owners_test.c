#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

static const char *const ana_line = "person 1: Ana Example; email ana@example.com; active\n";

static const char *const others[] = {"boss@example.com", "two@example.net", "three@example.org"};

static bool listed_as(uint32_t caller, uint8_t kind, const char *status) {
    char expected[256];
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    view_bench_reply reply = {.is_error = false, .text = expected};
    answered.call.ticket.person = caller;
    answered.call.ticket.caller = kind;
    (void)snprintf(expected, sizeof expected, "Active people: 1.\n%s%s", status, ana_line);
    return view_bench_reply_is(&answered, "", &reply);
}

static bool seeded_with(uint8_t count, const char *const *emails) {
    if (!view_bench_seed_pair()) return false;
    return view_bench_owners(count, emails) == EVTEST_OK;
}

static size_t signs_in(core_str_t text) {
    size_t signs = 0;
    for (size_t place = 0; place < text.len; place++) signs += text.ptr[place] == '@' ? 1u : 0u;
    return signs;
}

static void t_no_owners_leave_the_old_text_exactly(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    view_bench_reply reply = {.is_error = false,
                              .text = "Active people: 1.\nperson 1: Ana Example; email ana@example.com; active\n"};
    core_str_t text = {0};
    bool is_error = true;
    answered.call.ticket.person = 1;
    CHECK(test, seeded_with(0, others));
    CHECK(test, view_bench_reply_is(&answered, "", &reply));
    CHECK(test, view_bench_rendered(&text, &is_error));
    CHECK(test, strstr(text.ptr, "owner") == NULL);
}

static void t_the_one_owner_calling_is_an_owner(ctest_t *test) {
    static const char *const ana[] = {"ana@example.com"};
    CHECK(test, seeded_with(1, ana));
    CHECK(test, listed_as(1, CALL_CALLER_PERSON, "owners: 1; owner: yes\n"));
}

static void t_the_owner_match_ignores_ascii_case(ctest_t *test) {
    static const char *const ana[] = {"ANA@Example.COM"};
    CHECK(test, seeded_with(1, ana));
    CHECK(test, listed_as(1, CALL_CALLER_PERSON, "owners: 1; owner: yes\n"));
}

static void t_a_caller_not_listed_is_not_an_owner(ctest_t *test) {
    CHECK(test, seeded_with(1, others));
    CHECK(test, listed_as(1, CALL_CALLER_PERSON, "owners: 1; owner: no\n"));
}

static void t_a_removed_owner_is_not_an_owner(ctest_t *test) {
    static const char *const old[] = {"old@example.com"};
    CHECK(test, seeded_with(1, old));
    CHECK(test, listed_as(2, CALL_CALLER_PERSON, "owners: 1; owner: no\n"));
}

static void t_a_caller_that_is_not_a_person_is_not_an_owner(ctest_t *test) {
    static const char *const ana[] = {"ana@example.com"};
    CHECK(test, seeded_with(1, ana));
    CHECK(test, listed_as(1, CALL_CALLER_READER, "owners: 1; owner: no\n"));
    CHECK(test, listed_as(1, CALL_CALLER_LOGGED, "owners: 1; owner: no\n"));
}

static void t_four_owners_are_counted_and_never_shown(ctest_t *test) {
    static const char *const four[] = {"boss@example.com", "two@example.net", "three@example.org", "ana@example.com"};
    core_str_t text = {0};
    bool is_error = true;
    CHECK(test, seeded_with(4, four));
    CHECK(test, listed_as(1, CALL_CALLER_PERSON, "owners: 4; owner: yes\n"));
    CHECK(test, view_bench_rendered(&text, &is_error));
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, strstr(text.ptr, others[index]) == NULL);
    }
    CHECK_EQ_U64(test, signs_in(text), 1u);
}

CTEST_SUITE("people_view_owners",
            {"no_owners_leave_the_old_text_exactly", t_no_owners_leave_the_old_text_exactly},
            {"the_one_owner_calling_is_an_owner", t_the_one_owner_calling_is_an_owner},
            {"the_owner_match_ignores_ascii_case", t_the_owner_match_ignores_ascii_case},
            {"a_caller_not_listed_is_not_an_owner", t_a_caller_not_listed_is_not_an_owner},
            {"a_removed_owner_is_not_an_owner", t_a_removed_owner_is_not_an_owner},
            {"a_caller_that_is_not_a_person_is_not_an_owner", t_a_caller_that_is_not_a_person_is_not_an_owner},
            {"four_owners_are_counted_and_never_shown", t_four_owners_are_counted_and_never_shown})
