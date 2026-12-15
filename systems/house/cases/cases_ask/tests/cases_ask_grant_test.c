#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/shared/house_access/house_access.h"

static const char spill[] = "{\"title\":\"Spilled drink\",\"place\":\"inside\"}";
static const char owners_text[] = "Refused: only owners can grant or revoke access to a case; nothing was changed.\n";

static const char *pair(uint32_t case_id, uint32_t person, const char *rest) {
    static char text[256];
    const char *built = ask_bench_join("{\"case\":", case_id, ",\"person\":");
    size_t used = strlen(built);
    memcpy(text, built, used + 1u);
    built = ask_bench_join(text, person, rest);
    used = strlen(built);
    memcpy(text, built, used + 1u);
    return text;
}

static void t_an_owner_grants_view_access_and_it_is_audited(ctest_t *test) {
    uint32_t case_id = 0;
    const cases_keep_grant *grant = NULL;
    static char wanted[256];
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(spill);
    strcpy(wanted, ask_bench_join("Granted view access to case ", case_id, " for person 2 until 2027-01-31. Every view is recorded in "
                                                                       "the case audit.\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_GRANT, ASK_BENCH_OWNER, pair(case_id, ASK_BENCH_STAFF, ",\"level\":\"view\",\"until\":\"2027-01-31\"}"),
                                wanted));
    CHECK_EQ_U64(test, ask_bench_outputs(), 3);
    CHECK_EQ_U64(test, ask_bench_output_kind(0), CASES_ACCESS_SET);
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GRANT, CASES_SEEN_ALLOWED, case_id, 1));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    grant = cases_keep_grant_of(ask_bench_book(), case_id, ASK_BENCH_STAFF);
    CHECK(test, grant != NULL && grant->level == CASES_LEVEL_VIEW && grant->end_day == 20849);
}

static void t_a_revoke_removes_the_grant_and_a_second_one_says_nothing_changed(ctest_t *test) {
    uint32_t case_id = 0;
    static char wanted[256];
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(spill);
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GRANT, ASK_BENCH_OWNER, pair(case_id, ASK_BENCH_STAFF, ",\"level\":\"contribute\"}")) == EVTEST_OK);
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    strcpy(wanted, ask_bench_join("Revoked the access of person 2 to case ", case_id, ".\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_REVOKE, ASK_BENCH_OWNER, pair(case_id, ASK_BENCH_STAFF, "}"), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_REVOKE, CASES_SEEN_ALLOWED, case_id, 0));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, cases_keep_grant_of(ask_bench_book(), case_id, ASK_BENCH_STAFF) == NULL);
    strcpy(wanted, ask_bench_join("Nothing to revoke: person 2 has no access to case ", case_id, "; nothing was changed.\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_REVOKE, ASK_BENCH_OWNER, pair(case_id, ASK_BENCH_STAFF, "}"), wanted));
    CHECK_EQ_U64(test, ask_bench_outputs(), 2);
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_REVOKE, CASES_SEEN_ALLOWED, case_id, 0));
}

static void t_staff_and_grantees_may_not_grant_or_revoke(ctest_t *test) {
    uint32_t case_id = 0;
    static char wanted[256];
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(spill);
    strcpy(wanted, ask_bench_join("Not found: there is no case ", case_id, " that you may see.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GRANT, ASK_BENCH_STAFF, pair(case_id, ASK_BENCH_STAFF, ",\"level\":\"view\"}"), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GRANT, CASES_SEEN_REFUSED, case_id, 0));
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GRANT, ASK_BENCH_OWNER, pair(case_id, ASK_BENCH_STAFF, ",\"level\":\"contribute\"}")) == EVTEST_OK);
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GRANT, ASK_BENCH_STAFF, pair(case_id, ASK_BENCH_OTHER, ",\"level\":\"view\"}"), owners_text));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GRANT, CASES_SEEN_REFUSED, case_id, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_REVOKE, ASK_BENCH_STAFF, pair(case_id, ASK_BENCH_STAFF, "}"), owners_text));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_REVOKE, CASES_SEEN_REFUSED, case_id, 0));
}

static void t_grants_need_an_active_person_a_level_and_a_future_end(ctest_t *test) {
    static const char *const asks[][2] = {
        {",\"level\":\"view\"}", "person 3 is not an active directory person\n"},
        {",\"level\":\"admin\"}", "level must be view or contribute\n"},
        {"}", "level is required: view or contribute\n"},
        {",\"level\":\"view\",\"until\":\"2026-12-10\"}", "until must be today or later\n"},
        {",\"level\":\"view\",\"until\":\"tomorrow\"}", "until must be a day from 2000-01-01 to 2099-12-31 written YYYY-MM-DD\n"},
    };
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(spill);
    for (uint32_t index = 0; index < sizeof asks / sizeof asks[0]; index++) {
        uint32_t person = index == 0u ? ASK_BENCH_GONE : ASK_BENCH_STAFF;
        CHECK(test, ask_bench_refused_is(CASES_TOOL_GRANT, ASK_BENCH_OWNER, pair(case_id, person, asks[index][0]), asks[index][1]));
        CHECK(test, ask_bench_seen_is(HOUSE_CASE_GRANT, CASES_SEEN_INVALID, 0, 0));
    }
    CHECK_EQ_U64(test, cases_keep_grant_count(ask_bench_book()), 0);
}

static void t_a_case_with_16_grants_refuses_a_17th_person(ctest_t *test) {
    static cases_keep_state state;
    static char wanted[256];
    memset(&state, 0, sizeof state);
    cases_kit_at(ask_bench_time_us);
    cases_kit_open(&state, 7, "Seven", "");
    for (uint32_t person = 100; person < 116; person++) cases_kit_grant(&state, 7, person, CASES_LEVEL_VIEW);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&state));
    strcpy(wanted, ask_bench_join("Refused: case ", 7, " already grants access to 16 people, the most; revoke one first; nothing was "
                                                   "changed.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GRANT, ASK_BENCH_OWNER, pair(7, ASK_BENCH_STAFF, ",\"level\":\"view\"}"), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GRANT, CASES_SEEN_REFUSED, 7, 0));
}

static void t_an_erased_case_is_not_found_for_owners_too(ctest_t *test) {
    static cases_keep_state state;
    memset(&state, 0, sizeof state);
    cases_kit_at(ask_bench_time_us);
    cases_kit_open(&state, 7, "Seven", "");
    cases_kit_erase(&state, 7);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&state));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GRANT, ASK_BENCH_OWNER, pair(7, ASK_BENCH_STAFF, ",\"level\":\"view\"}"),
                                 "Not found: there is no case 7 that you may see.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GRANT, CASES_SEEN_NOT_FOUND, 7, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_OWNER, "{\"case\":7}", "Not found: there is no case 7 that you may see.\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_LIST, ASK_BENCH_OWNER, "{}", "No cases that you may see.\n"));
}

static void t_an_email_change_ends_the_access_of_that_person(ctest_t *test) {
    static cases_keep_state state;
    memset(&state, 0, sizeof state);
    cases_kit_at(ask_bench_time_us);
    cases_kit_open(&state, 7, "Seven", "");
    cases_kit_grant(&state, 7, ASK_BENCH_STAFF, CASES_LEVEL_VIEW);
    cases_kit_person_gone(&state, ASK_BENCH_STAFF, false);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&state));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_STAFF, "{\"case\":7}", "Not found: there is no case 7 that you may see.\n"));
}

CTEST_SUITE("cases_ask_grant", {"an_owner_grants_view_access_and_it_is_audited", t_an_owner_grants_view_access_and_it_is_audited},
            {"a_revoke_removes_the_grant_and_a_second_one_says_nothing_changed",
             t_a_revoke_removes_the_grant_and_a_second_one_says_nothing_changed},
            {"staff_and_grantees_may_not_grant_or_revoke", t_staff_and_grantees_may_not_grant_or_revoke},
            {"grants_need_an_active_person_a_level_and_a_future_end", t_grants_need_an_active_person_a_level_and_a_future_end},
            {"a_case_with_16_grants_refuses_a_17th_person", t_a_case_with_16_grants_refuses_a_17th_person},
            {"an_erased_case_is_not_found_for_owners_too", t_an_erased_case_is_not_found_for_owners_too},
            {"an_email_change_ends_the_access_of_that_person", t_an_email_change_ends_the_access_of_that_person})
