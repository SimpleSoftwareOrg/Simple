#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/shared/house_access/house_access.h"

enum { ARGS_ROOM = 1024, FULL_ROWS = 256 };

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\"}";
static const char series[] = "00112233445566778899aabbccddeeff";
static char args[ARGS_ROOM];
static cases_keep_state keep;
static cases_file_state file;

typedef struct ban_case {
    uint32_t case_id;
    uint32_t profile;
    uint32_t other;
} ban_case;

static const char *outcome_args(const ban_case *setup, uint32_t profile, const char *rest) {
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"profile\":%u%s}", (unsigned)setup->case_id, (unsigned)profile, rest);
    return args;
}

static bool viewed_is(uint8_t action, uint8_t outcome, uint32_t case_id, uint32_t profile) {
    cases_viewed seen;
    if (ask_bench_count_of(CASES_VIEWED) != 1u || !ask_bench_viewed(&seen)) return false;
    return seen.action == action && seen.outcome == outcome && seen.case_id == case_id && seen.profile == profile;
}

static uint32_t new_profile(const char *alias) {
    bool is_error = true;
    const char *reply = NULL;
    uint32_t profile = 0;
    (void)snprintf(args, sizeof args, "{\"alias\":\"%s\"}", alias);
    if (ask_bench_ask_as(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, args) != EVTEST_OK) return 0;
    reply = ask_bench_reply(&is_error);
    if (reply == NULL || is_error) return 0;
    profile = ask_bench_number_after(reply, "Saved profile ");
    return ask_bench_fold_outputs() == EVTEST_OK ? profile : 0u;
}

static bool set_up(ban_case *setup) {
    if (!ask_bench_reset()) return false;
    setup->case_id = ask_bench_open(fight);
    setup->profile = new_profile("guest-a");
    setup->other = new_profile("guest-b");
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"profile\":%u,\"role\":\"subject\"}", (unsigned)setup->case_id,
                   (unsigned)setup->profile);
    if (!ask_bench_did(CASES_TOOL_ROLE, ASK_BENCH_OWNER, args)) return false;
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"person\":2,\"level\":\"contribute\"}", (unsigned)setup->case_id);
    return ask_bench_did(CASES_TOOL_GRANT, ASK_BENCH_OWNER, args);
}

static void t_only_owners_record_an_outcome_for_a_linked_profile(ctest_t *test) {
    ban_case setup;
    CHECK(test, set_up(&setup));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_STAFF, outcome_args(&setup, setup.profile, ",\"outcome\":\"warned\""),
                                     ask_bench_fill("Refused: you may not do this with case #; nothing was changed.\n", setup.case_id, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_SET_OUTCOME, CASES_SEEN_REFUSED, setup.case_id, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(&setup, setup.other, ",\"outcome\":\"warned\""),
                                     ask_bench_fill("profile # is not part of this case; set its role first\n", setup.other, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_SET_OUTCOME, CASES_SEEN_INVALID, setup.case_id, setup.other));
}

static void t_a_ban_needs_its_days_and_other_outcomes_take_none(ctest_t *test) {
    ban_case setup;
    CHECK(test, set_up(&setup));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(&setup, setup.profile, ",\"outcome\":\"banned\""),
                                     "a ban needs from and until, its first and last night\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER,
                                     outcome_args(&setup, setup.profile, ",\"outcome\":\"warned\",\"until\":\"2027-01-01\""),
                                     "from, until, scope and series are only for a ban\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER,
                                     outcome_args(&setup, setup.profile,
                                                  ",\"outcome\":\"banned\",\"from\":\"2027-01-02\",\"until\":\"2027-01-01\""),
                                     "until must be on or after from\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER,
                                    outcome_args(&setup, setup.profile, ",\"outcome\":\"warned\",\"authority\":\"Door team\""),
                                    ask_bench_fill("Recorded the outcome for profile # in case #: warned (Door team); decided on 2026-12-11.\n",
                                                   setup.profile, setup.case_id)));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_OUTCOME_SET), 1);
    CHECK(test, viewed_is(HOUSE_CASE_SET_OUTCOME, CASES_SEEN_ALLOWED, setup.case_id, setup.profile));
}

static const char *ban_rest(void) {
    return ",\"outcome\":\"banned\",\"from\":\"2026-12-11\",\"until\":\"2027-03-11\",\"authority\":\"Door team\",\"reference\":\"Note 4\"";
}

static const char banned_text[] = "People:\n- guest-a (profile #): subject; outcome: banned from the night of 2026-12-11 to the "
                                  "night of 2027-03-11, both included, every event (Door team, Note 4)\n";

static void t_a_ban_shows_in_the_case_and_to_every_active_staff_member(ctest_t *test) {
    ban_case setup;
    const char *reply = NULL;
    CHECK(test, set_up(&setup));
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(&setup, setup.profile, ban_rest())));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_STAFF, outcome_args(&setup, 0, ""), "unknown argument: profile.\n"));
    (void)snprintf(args, sizeof args, "{\"case\":%u}", (unsigned)setup.case_id);
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_STAFF, args) == EVTEST_OK);
    reply = ask_bench_reply(&(bool){true});
    CHECK(test, reply != NULL && strstr(reply, ask_bench_fill(banned_text, setup.profile, 0)) != NULL);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_BANS, ASK_BENCH_OTHER, "{}",
                                    "- guest-a: banned until the night of 2027-03-11, included, from every event\n"
                                    "Active bans on the night of 2026-12-11: 1.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_BANS, CASES_SEEN_ALLOWED, 0, 0));
}

static void t_the_ban_list_names_no_case_and_strangers_may_not_see_it(ctest_t *test) {
    ban_case setup;
    char case_number[16];
    const char *reply = NULL;
    CHECK(test, set_up(&setup));
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(&setup, setup.profile, ban_rest())));
    CHECK(test, ask_bench_ask_as(CASES_TOOL_BANS, ASK_BENCH_OTHER, "{}") == EVTEST_OK);
    (void)snprintf(case_number, sizeof case_number, "%u", (unsigned)setup.case_id);
    reply = ask_bench_reply(&(bool){true});
    CHECK(test, reply != NULL && strstr(reply, case_number) == NULL);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_BANS, ASK_BENCH_STRANGER, "{}",
                                     "Refused: case files are for owners and the people they grant, signed in as a person; nothing was "
                                     "shown or changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_BANS, CASES_SEEN_REFUSED, 0, 0));
}

static void t_a_series_ban_names_its_series_and_a_future_ban_is_not_active(ctest_t *test) {
    static char rest[ARGS_ROOM];
    ban_case setup;
    CHECK(test, set_up(&setup));
    (void)snprintf(rest, sizeof rest, ",\"outcome\":\"banned\",\"from\":\"2026-12-01\",\"until\":\"2026-12-11\",\"scope\":\"series\","
                   "\"series\":\"%s\"", series);
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(&setup, setup.profile, rest)));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_BANS, ASK_BENCH_STAFF, "{}",
                                    "- guest-a: banned until the night of 2026-12-11, included, from the series "
                                    "00112233445566778899aabbccddeeff\nActive bans on the night of 2026-12-11: 1.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER,
                                     outcome_args(&setup, setup.profile, ",\"outcome\":\"banned\",\"from\":\"2026-12-12\",\"until\":"
                                                                         "\"2026-12-20\",\"scope\":\"series\",\"series\":\"0011\""),
                                     "series must be 1 to 4 calendar series ids of 32 hex digits, separated by spaces\n"));
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER,
                              outcome_args(&setup, setup.profile, ",\"outcome\":\"banned\",\"from\":\"2026-12-12\",\"until\":\"2026-12-20\"")));
    CHECK_EQ_U64(test, ask_bench_actions()->outcome_count, 1);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_BANS, ASK_BENCH_STAFF, "{}", "No bans are active on the night of 2026-12-11.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_BANS, CASES_SEEN_ALLOWED, 0, 0));
}

typedef struct text_step {
    const char *rest;
    const char *texts;
    uint16_t authority_bytes;
} text_step;

static const text_step text_steps[] = {
    {",\"outcome\":\"warned\"", "Door teamNote 4", 9},
    {",\"outcome\":\"warned\",\"reference\":\"Note 52\"", "Door teamNote 52", 9},
    {",\"outcome\":\"warned\",\"authority\":\"\"", "Note 52", 0},
    {",\"outcome\":\"warned\",\"authority\":\"Office\"", "OfficeNote 52", 6},
    {",\"outcome\":\"warned\",\"reference\":\"\"", "Office", 6},
    {",\"outcome\":\"warned\",\"authority\":\"\"", "", 0},
    {",\"outcome\":\"talked\"", "", 0},
};

static bool step_holds(const ban_case *setup, const text_step *step) {
    const cases_file_outcome *found = NULL;
    if (!ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(setup, setup->profile, step->rest))) return false;
    found = cases_file_outcome_of(ask_bench_actions(), setup->case_id, setup->profile);
    if (found == NULL || found->authority_bytes != step->authority_bytes) return false;
    return file_kit_is(cases_file_outcome_text(ask_bench_actions(), found), step->texts);
}

static void t_a_text_left_out_stays_and_an_empty_one_clears_it(ctest_t *test) {
    ban_case setup;
    CHECK(test, set_up(&setup));
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(&setup, setup.profile, ban_rest())));
    for (size_t index = 0; index < sizeof text_steps / sizeof text_steps[0]; index++) CHECK(test, step_holds(&setup, &text_steps[index]));
}

static void t_another_outcome_ends_the_ban_and_keeps_its_texts(ctest_t *test) {
    const cases_file_outcome *found = NULL;
    ban_case setup;
    CHECK(test, set_up(&setup));
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, outcome_args(&setup, setup.profile, ban_rest())));
    CHECK(test, step_holds(&setup, &text_steps[0]));
    found = cases_file_outcome_of(ask_bench_actions(), setup.case_id, setup.profile);
    if (found == NULL) return;
    CHECK_EQ_I64(test, found->ban_from, 0);
    CHECK_EQ_I64(test, found->ban_to, 0);
    CHECK_EQ_U64(test, found->ban_scope, CASES_BAN_NONE);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_BANS, ASK_BENCH_STAFF, "{}", "No bans are active on the night of 2026-12-11.\n"));
}

static void t_a_full_outcome_table_refuses_and_keeps_every_outcome(ctest_t *test) {
    file_kit_ban row = {.case_id = 1, .outcome = CASES_OUTCOME_WARNED};
    memset(&keep, 0, sizeof keep);
    memset(&file, 0, sizeof file);
    cases_kit_at(ask_bench_time_us);
    cases_kit_open(&keep, 1, "Case", "");
    for (uint32_t profile = 1; profile <= FULL_ROWS + 1u; profile++) {
        file_kit_alias(&file, profile, "guest");
        file_kit_role(&file, 1, profile, CASES_ROLE_SUBJECT);
        row.profile = profile;
        if (profile <= FULL_ROWS) file_kit_outcome(&file, &row);
    }
    CHECK(test, ask_bench_reset() && ask_bench_preset(&keep) && ask_bench_preset_file(&file));
    CHECK_EQ_U64(test, ask_bench_actions()->outcome_count, FULL_ROWS);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, "{\"case\":1,\"profile\":257,\"outcome\":\"talked\"}",
                                     "Refused: the case files hold 256 outcomes, the most they can; nothing was changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_SET_OUTCOME, CASES_SEEN_INVALID, 1, 257));
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, "{\"case\":1,\"profile\":256,\"outcome\":\"talked\"}"));
    CHECK_EQ_U64(test, ask_bench_actions()->outcome_count, FULL_ROWS);
    CHECK_EQ_U64(test, cases_file_outcome_of(ask_bench_actions(), 1, 256)->outcome, CASES_OUTCOME_TALKED);
    CHECK_EQ_U64(test, cases_file_outcome_of(ask_bench_actions(), 1, 1)->outcome, CASES_OUTCOME_WARNED);
}

CTEST_SUITE("cases_ask_outcome", {"only_owners_record_an_outcome_for_a_linked_profile", t_only_owners_record_an_outcome_for_a_linked_profile},
            {"a_ban_needs_its_days_and_other_outcomes_take_none", t_a_ban_needs_its_days_and_other_outcomes_take_none},
            {"the_ban_list_names_no_case_and_strangers_may_not_see_it", t_the_ban_list_names_no_case_and_strangers_may_not_see_it},
            {"a_ban_shows_in_the_case_and_to_every_active_staff_member", t_a_ban_shows_in_the_case_and_to_every_active_staff_member},
            {"a_series_ban_names_its_series_and_a_future_ban_is_inactive",
             t_a_series_ban_names_its_series_and_a_future_ban_is_not_active},
            {"a_text_left_out_stays_and_an_empty_one_clears_it", t_a_text_left_out_stays_and_an_empty_one_clears_it},
            {"another_outcome_ends_the_ban_and_keeps_its_texts", t_another_outcome_ends_the_ban_and_keeps_its_texts},
            {"a_full_outcome_table_refuses_and_keeps_every_outcome", t_a_full_outcome_table_refuses_and_keeps_every_outcome})
