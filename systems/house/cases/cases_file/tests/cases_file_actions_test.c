#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"

static cases_file_state state;
static char big_text[CASES_ENTRY_TEXT_MAX + 1];

static void reset(void) {
    memset(&state, 0, sizeof state);
}

static bool action_is(uint32_t case_id, uint32_t action, const char *what, const char *result) {
    const cases_file_action *found = cases_file_action_of(&state.actions, case_id, action);
    if (found == NULL) return false;
    return file_kit_is(cases_file_action_what(&state.actions, found), what) &&
           file_kit_is(cases_file_action_result(&state.actions, found), result);
}

static void t_entries_are_kept_in_order_with_their_text(ctest_t *test) {
    reset();
    file_kit_entry(&state, 7, 1, "guest-a shouted at the bar.");
    file_kit_entry(&state, 8, 1, "Camera 2 saw it.");
    file_kit_entry(&state, 7, 2, "guest-a left.");
    CHECK_EQ_U64(test, state.entries.count, 3);
    CHECK_EQ_U64(test, cases_file_entry_count(&state.entries, 7), 2);
    CHECK(test, file_kit_is(cases_file_entry_text(&state.entries, &state.entries.entries[2]), "guest-a left."));
    CHECK_EQ_U64(test, state.entries.entries[1].recorder, FILE_KIT_EDITOR);
    CHECK_EQ_U64(test, state.entries.used, 56);
    file_kit_entry(&state, 0, 3, "no case");
    file_kit_entry(&state, 7, 0, "no entry");
    CHECK_EQ_U64(test, state.entries.dropped, 2);
    CHECK(test, file_kit_sound(&state));
}

static void t_the_entries_hold_1024_rows_and_refuse_the_next(ctest_t *test) {
    reset();
    for (uint32_t entry = 1; entry <= CASES_FILE_ENTRIES; entry++) file_kit_entry(&state, 7, entry, "seen");
    file_kit_entry(&state, 7, 1025, "one more");
    CHECK_EQ_U64(test, state.entries.count, 1024);
    CHECK_EQ_U64(test, state.entries.dropped, 1);
    CHECK_EQ_U64(test, state.entries.used, 4096);
    CHECK(test, file_kit_is(cases_file_entry_text(&state.entries, &state.entries.entries[1023]), "seen"));
    CHECK(test, file_kit_sound(&state));
}

static void t_a_full_entry_pool_refuses_the_entry(ctest_t *test) {
    reset();
    memset(big_text, 'e', CASES_ENTRY_TEXT_MAX);
    for (uint32_t entry = 1; entry <= 4; entry++) file_kit_entry(&state, 7, entry, big_text);
    CHECK_EQ_U64(test, state.entries.used, 128000);
    file_kit_entry(&state, 7, 5, big_text);
    CHECK_EQ_U64(test, state.entries.count, 4);
    CHECK_EQ_U64(test, state.entries.dropped, 1);
    file_kit_entry(&state, 7, 5, big_text + 28928);
    CHECK_EQ_U64(test, state.entries.used, 131072);
    CHECK_EQ_U64(test, state.entries.count, 5);
    CHECK(test, file_kit_sound(&state));
}

static void t_an_action_is_set_changed_and_done(ctest_t *test) {
    reset();
    file_kit_action(&state, 7, 1, "Call the police");
    file_kit_action(&state, 7, 2, "Check camera 2");
    file_kit_done(&state, 7, 1, "Report 12 taken");
    file_kit_action(&state, 7, 1, "Call the police station");
    CHECK(test, action_is(7, 1, "Call the police station", "Report 12 taken"));
    CHECK(test, action_is(7, 2, "Check camera 2", ""));
    CHECK_EQ_U64(test, cases_file_action_of(&state.actions, 7, 1)->done, 1);
    CHECK_EQ_U64(test, cases_file_next_action(&state.actions, 7), 3);
    CHECK_EQ_U64(test, cases_file_next_action(&state.actions, 8), 1);
    file_kit_done(&state, 7, 3, "no such action");
    CHECK_EQ_U64(test, state.actions.dropped, 1);
    CHECK_EQ_U64(test, state.actions.used, 52);
    CHECK(test, file_kit_sound(&state));
}

static void t_the_actions_hold_512_rows_and_a_full_pool_keeps_the_old_text(ctest_t *test) {
    reset();
    memset(big_text, 'w', CASES_ENTRY_TEXT_MAX);
    big_text[CASES_WHAT_MAX] = 0;
    for (uint32_t action = 1; action <= CASES_FILE_ACTIONS + 1u; action++) file_kit_action(&state, 7, action, "x");
    CHECK_EQ_U64(test, state.actions.action_count, 512);
    CHECK_EQ_U64(test, state.actions.dropped, 1);
    for (uint32_t action = 1; action <= 64; action++) file_kit_action(&state, 7, action, big_text);
    CHECK_EQ_U64(test, state.actions.used, 32448);
    file_kit_action(&state, 7, 65, big_text);
    CHECK(test, action_is(7, 65, "x", ""));
    file_kit_done(&state, 7, 65, big_text);
    CHECK(test, action_is(7, 65, "x", ""));
    CHECK_EQ_U64(test, state.actions.dropped, 3);
    CHECK(test, action_is(7, 1, big_text, ""));
    CHECK(test, file_kit_sound(&state));
}

static void t_a_ban_is_kept_and_a_new_outcome_replaces_it(ctest_t *test) {
    file_kit_ban ban = {.case_id = 7, .profile = 41, .from = 20800, .until = 20830, .outcome = CASES_OUTCOME_BANNED,
                        .scope = CASES_BAN_ALL, .authority = "Police", .reference = "R-1"};
    const cases_file_outcome *found = NULL;
    reset();
    file_kit_outcome(&state, &ban);
    found = cases_file_outcome_of(&state.actions, 7, 41);
    CHECK(test, found != NULL && cases_file_ban_holds(found));
    CHECK(test, found != NULL && file_kit_is(cases_file_outcome_text(&state.actions, found), "PoliceR-1"));
    ban.outcome = CASES_OUTCOME_WARNED;
    ban.authority = NULL;
    file_kit_outcome(&state, &ban);
    CHECK_EQ_U64(test, state.actions.outcome_count, 1);
    CHECK(test, found != NULL && !cases_file_ban_holds(found) && found->ban_to == 0 && found->outcome == CASES_OUTCOME_WARNED);
    CHECK_EQ_U64(test, state.actions.used, 3);
    CHECK(test, file_kit_sound(&state));
}

static void t_a_ban_out_of_order_or_without_scope_keeps_no_window(ctest_t *test) {
    file_kit_ban ban = {.case_id = 7, .profile = 41, .from = 20830, .until = 20800, .outcome = CASES_OUTCOME_BANNED,
                        .scope = CASES_BAN_ALL};
    reset();
    file_kit_outcome(&state, &ban);
    CHECK(test, !cases_file_ban_holds(&state.actions.outcomes[0]));
    ban = (file_kit_ban){.case_id = 7, .profile = 42, .from = 20800, .until = 20800, .outcome = CASES_OUTCOME_BANNED,
                         .scope = CASES_BAN_SERIES, .series_count = 2};
    file_kit_outcome(&state, &ban);
    CHECK(test, cases_file_ban_holds(&state.actions.outcomes[1]));
    CHECK_EQ_U64(test, state.actions.outcomes[1].series[31], 0xA5);
    CHECK_EQ_U64(test, state.actions.outcomes[1].series[32], 0);
    ban.series_count = 0;
    file_kit_outcome(&state, &ban);
    CHECK(test, !cases_file_ban_holds(&state.actions.outcomes[1]));
    ban.outcome = CASES_OUTCOME_REPORTED + 1;
    file_kit_outcome(&state, &ban);
    CHECK_EQ_U64(test, state.actions.dropped, 1);
    CHECK(test, file_kit_sound(&state));
}

static void t_the_outcomes_hold_256_rows_and_refuse_the_next(ctest_t *test) {
    file_kit_ban ban = {.case_id = 7, .outcome = CASES_OUTCOME_TALKED, .authority = "Door"};
    reset();
    for (uint32_t profile = 1; profile <= CASES_FILE_OUTCOMES + 1u; profile++) {
        ban.profile = profile;
        file_kit_outcome(&state, &ban);
    }
    CHECK_EQ_U64(test, state.actions.outcome_count, 256);
    CHECK_EQ_U64(test, state.actions.dropped, 1);
    CHECK(test, cases_file_outcome_of(&state.actions, 7, 257) == NULL);
    CHECK_EQ_U64(test, state.actions.used, 1024);
    CHECK(test, file_kit_sound(&state));
}

CTEST_SUITE("cases_file_actions", {"entries_are_kept_in_order_with_their_text", t_entries_are_kept_in_order_with_their_text},
            {"the_entries_hold_1024_rows_and_refuse_the_next", t_the_entries_hold_1024_rows_and_refuse_the_next},
            {"a_full_entry_pool_refuses_the_entry", t_a_full_entry_pool_refuses_the_entry},
            {"an_action_is_set_changed_and_done", t_an_action_is_set_changed_and_done},
            {"the_actions_hold_512_rows_and_a_full_pool_keeps_the_old_text",
             t_the_actions_hold_512_rows_and_a_full_pool_keeps_the_old_text},
            {"a_ban_is_kept_and_a_new_outcome_replaces_it", t_a_ban_is_kept_and_a_new_outcome_replaces_it},
            {"a_ban_out_of_order_or_without_scope_keeps_no_window", t_a_ban_out_of_order_or_without_scope_keeps_no_window},
            {"the_outcomes_hold_256_rows_and_refuse_the_next", t_the_outcomes_hold_256_rows_and_refuse_the_next})
