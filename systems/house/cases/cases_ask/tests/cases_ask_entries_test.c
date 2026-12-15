#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/shared/house_access/house_access.h"

enum { ARGS_ROOM = 40960, BIG_ENTRY = 32000, BIG_ENTRIES = 4, LAST_ROOM = 3072, WHAT_FULL = 500, WHAT_ROWS = 65 };

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\"}";
static const char spill[] = "{\"title\":\"Spilled drink\",\"place\":\"inside\"}";
static char args[ARGS_ROOM];
static char big[BIG_ENTRY + 1];
static cases_keep_state keep;
static cases_file_state file;

static const char *entry_args(uint32_t case_id, const char *text, const char *source) {
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"text\":\"%s\",\"source\":\"%s\"}", (unsigned)case_id, text, source);
    return args;
}

static const char *case_args(uint32_t case_id, const char *rest) {
    (void)snprintf(args, sizeof args, "{\"case\":%u%s}", (unsigned)case_id, rest);
    return args;
}

static const char *what_args(uint32_t case_id, const char *what) {
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"what\":\"%s\"}", (unsigned)case_id, what);
    return args;
}

static bool granted(uint32_t case_id, uint32_t person, const char *level) {
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"person\":%u,\"level\":\"%s\"}", (unsigned)case_id, (unsigned)person, level);
    return ask_bench_did(CASES_TOOL_GRANT, ASK_BENCH_OWNER, args);
}

static bool viewed_is(uint8_t action, uint8_t outcome, uint32_t case_id, uint16_t items) {
    return ask_bench_count_of(CASES_VIEWED) == 1u && ask_bench_seen_is(action, outcome, case_id, items);
}

static uint32_t case_with_grants(void) {
    uint32_t case_id = 0;
    if (!ask_bench_reset()) return 0;
    case_id = ask_bench_open(fight);
    if (!granted(case_id, ASK_BENCH_STAFF, "contribute") || !granted(case_id, ASK_BENCH_OTHER, "view")) return 0;
    return case_id;
}

static void t_a_contributor_adds_entries_only_within_the_grant(ctest_t *test) {
    uint32_t case_id = case_with_grants();
    uint32_t other = ask_bench_open(spill);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_ENTRY, ASK_BENCH_STAFF, entry_args(case_id, "Guest-a left at 23:10.", "camera"),
                                    ask_bench_fill("Added entry 1 to case #. Use aliases, never real names: entries are "
                                                   "never changed or removed.\n", case_id, 0)));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ENTRY_ADDED), 1);
    CHECK(test, viewed_is(HOUSE_CASE_ADD_ENTRY, CASES_SEEN_ALLOWED, case_id, 1));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ENTRY, ASK_BENCH_OTHER, entry_args(case_id, "Seen.", "staff"),
                                     ask_bench_fill("Refused: you may not do this with case #; nothing was changed.\n", case_id, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_ADD_ENTRY, CASES_SEEN_REFUSED, case_id, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ENTRY, ASK_BENCH_STAFF, entry_args(other, "Seen.", "staff"),
                                     ask_bench_fill("Not found: there is no case # that you may see.\n", other, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_ADD_ENTRY, CASES_SEEN_REFUSED, other, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ENTRY, ASK_BENCH_STAFF, entry_args(case_id, "", "staff"),
                                     "text must be 1 to 32000 bytes of text; new line and tab are its only control characters\n"));
    CHECK(test, ask_bench_did(CASES_TOOL_ENTRY, ASK_BENCH_OWNER, case_args(case_id, ",\"text\":\"Second.\"")));
    CHECK_EQ_U64(test, ask_bench_entries()->count, 2);
}

static void t_a_viewer_lists_the_entries_in_order(ctest_t *test) {
    uint32_t case_id = case_with_grants();
    CHECK(test, ask_bench_did(CASES_TOOL_ENTRY, ASK_BENCH_STAFF, entry_args(case_id, "Guest-a left.", "camera")));
    CHECK(test, ask_bench_did(CASES_TOOL_ENTRY, ASK_BENCH_OWNER, case_args(case_id, ",\"text\":\"Second.\"")));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_ENTRIES, ASK_BENCH_OTHER, case_args(case_id, ""),
                                    "Entry 1, 2026-12-11 16:40, recorded by staff-a, from camera:\nGuest-a left.\n\n"
                                    "Entry 2, 2026-12-11 16:40, recorded by owner-a, from staff:\nSecond.\n\nShowing 2 of 2 entries.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_GET, CASES_SEEN_ALLOWED, case_id, 2));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_ENTRIES, ASK_BENCH_OWNER, case_args(case_id, ",\"offset\":1"),
                                    "Entry 2, 2026-12-11 16:40, recorded by owner-a, from staff:\nSecond.\n\nShowing 1 of 2 entries.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ENTRIES, ASK_BENCH_GONE, case_args(case_id, ""),
                                     "Refused: case files are for owners and the people they grant, signed in as a person; nothing was "
                                     "shown or changed.\n"));
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_OTHER, case_args(case_id, "")) == EVTEST_OK);
    CHECK(test, strstr(ask_bench_reply(&(bool){true}), "Entries: 2; list_case_entries shows them.\n") != NULL);
}

static void preset_cases(uint32_t count) {
    memset(&keep, 0, sizeof keep);
    memset(&file, 0, sizeof file);
    cases_kit_at(ask_bench_time_us);
    for (uint32_t index = 1; index <= count; index++) cases_kit_open(&keep, index, "Case", "");
}

static bool preset_bench(void) {
    return ask_bench_reset() && ask_bench_preset(&keep) && ask_bench_preset_file(&file);
}

static void t_a_full_entry_table_refuses_and_keeps_every_entry(ctest_t *test) {
    preset_cases(2);
    for (uint32_t index = 1; index <= CASES_FILE_ENTRIES; index++) file_kit_entry(&file, 1, index, "Note.");
    CHECK(test, preset_bench());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ENTRY, ASK_BENCH_OWNER, entry_args(2, "More.", "staff"),
                                     "Refused: the case files hold 1024 entries, the most they can; nothing was changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_ADD_ENTRY, CASES_SEEN_INVALID, 2, 0));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_entries()->count, 1024);
    CHECK(test, ask_bench_ask_as(CASES_TOOL_ENTRIES, ASK_BENCH_OWNER, case_args(1, ",\"offset\":1000")) == EVTEST_OK);
    CHECK(test, strstr(ask_bench_reply(&(bool){true}), "Entry 1024, ") != NULL);
    CHECK(test, viewed_is(HOUSE_CASE_GET, CASES_SEEN_ALLOWED, 1, 24));
}

static void t_full_entry_texts_refuse_and_long_entries_page_one_by_one(ctest_t *test) {
    memset(big, 'x', BIG_ENTRY);
    preset_cases(2);
    for (uint32_t index = 1; index <= BIG_ENTRIES; index++) file_kit_entry(&file, 1, index, big);
    CHECK(test, preset_bench());
    big[LAST_ROOM + 1u] = 0;
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ENTRY, ASK_BENCH_OWNER, entry_args(2, big, "staff"),
                                     "Refused: the entry texts are full; nothing was changed.\n"));
    big[LAST_ROOM] = 0;
    CHECK(test, ask_bench_did(CASES_TOOL_ENTRY, ASK_BENCH_OWNER, entry_args(2, big, "staff")));
    CHECK_EQ_U64(test, ask_bench_entries()->used, CASES_FILE_ENTRY_POOL);
    CHECK(test, ask_bench_ask_as(CASES_TOOL_ENTRIES, ASK_BENCH_OWNER, case_args(1, ",\"offset\":2")) == EVTEST_OK);
    CHECK(test, strstr(ask_bench_reply(&(bool){true}), "Showing 1 of 4 entries; ask list_case_entries with offset 3 for more.\n") != NULL);
    CHECK(test, viewed_is(HOUSE_CASE_GET, CASES_SEEN_ALLOWED, 1, 1));
}

static const char call_back[] = ",\"what\":\"Call guest-a back\",\"due\":\"2026-12-14\",\"assignee\":2";

static void t_contributors_add_actions_and_viewers_may_not(ctest_t *test) {
    uint32_t case_id = case_with_grants();
    CHECK(test, ask_bench_answer_is(CASES_TOOL_ACTION, ASK_BENCH_STAFF, case_args(case_id, call_back),
                                    ask_bench_fill("Saved action 1 of case #.\n", case_id, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_ADD_ACTION, CASES_SEEN_ALLOWED, case_id, 1));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ACTION, ASK_BENCH_OTHER, case_args(case_id, ",\"what\":\"Ring\""),
                                     ask_bench_fill("Refused: you may not do this with case #; nothing was changed.\n", case_id, 0)));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ACTION, ASK_BENCH_OWNER, case_args(case_id, ",\"what\":\"Ring\",\"assignee\":3"),
                                     "assignee 3 is not an active directory person\n"));
}

static void t_contributors_complete_actions_and_viewers_see_them(ctest_t *test) {
    uint32_t case_id = case_with_grants();
    CHECK(test, ask_bench_did(CASES_TOOL_ACTION, ASK_BENCH_STAFF, case_args(case_id, call_back)));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_DONE, ASK_BENCH_STAFF, case_args(case_id, ",\"number\":1,\"result\":\"Called.\""),
                                    ask_bench_fill("Action 1 of case # is done.\n", case_id, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_COMPLETE_ACTION, CASES_SEEN_ALLOWED, case_id, 1));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_DONE, ASK_BENCH_OWNER, case_args(case_id, ",\"number\":7"),
                                     "Not found: this case has no action 7; nothing was changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_COMPLETE_ACTION, CASES_SEEN_INVALID, case_id, 0));
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_OTHER, case_args(case_id, "")) == EVTEST_OK);
    CHECK(test, strstr(ask_bench_reply(&(bool){true}), "Actions:\n- 1. Call guest-a back; due 2026-12-14; for staff-a; done: Called.\n") != NULL);
}

static void t_owners_open_an_action_again_and_rewrite_it(ctest_t *test) {
    uint32_t case_id = case_with_grants();
    CHECK(test, ask_bench_did(CASES_TOOL_ACTION, ASK_BENCH_STAFF, case_args(case_id, call_back)));
    CHECK(test, ask_bench_did(CASES_TOOL_DONE, ASK_BENCH_STAFF, case_args(case_id, ",\"number\":1,\"result\":\"Called.\"")));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_DONE, ASK_BENCH_OWNER, case_args(case_id, ",\"number\":1,\"done\":false"),
                                    ask_bench_fill("Action 1 of case # is open again.\n", case_id, 0)));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, ask_bench_did(CASES_TOOL_ACTION, ASK_BENCH_OWNER, case_args(case_id, ",\"number\":1,\"what\":\"Call guest-a\"")));
    CHECK_EQ_U64(test, ask_bench_actions()->action_count, 1);
}

static void t_full_action_tables_refuse_and_keep_every_action(ctest_t *test) {
    preset_cases(2);
    for (uint32_t index = 1; index <= CASES_FILE_ACTIONS; index++) file_kit_action(&file, 1, index, "Ring.");
    CHECK(test, preset_bench());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ACTION, ASK_BENCH_OWNER, case_args(2, ",\"what\":\"Ring\""),
                                     "Refused: the case files hold 512 actions, the most they can; nothing was changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_ADD_ACTION, CASES_SEEN_INVALID, 2, 0));
    CHECK(test, ask_bench_did(CASES_TOOL_DONE, ASK_BENCH_OWNER, case_args(1, ",\"number\":512")));
    CHECK_EQ_U64(test, ask_bench_actions()->action_count, 512);
    memset(big, 'w', WHAT_FULL);
    big[WHAT_FULL] = 0;
    preset_cases(2);
    for (uint32_t index = 1; index <= WHAT_ROWS; index++) file_kit_action(&file, 1, index, big);
    CHECK(test, preset_bench());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ACTION, ASK_BENCH_OWNER, what_args(2, big),
                                     "Refused: the action texts are full; nothing was changed.\n"));
    CHECK(test, ask_bench_did(CASES_TOOL_ACTION, ASK_BENCH_OWNER, case_args(2, ",\"what\":\"Ring\"")));
    CHECK_EQ_U64(test, ask_bench_actions()->action_count, WHAT_ROWS + 1u);
}

static void t_a_case_that_used_every_action_number_refuses_a_new_one(ctest_t *test) {
    preset_cases(2);
    file_kit_action(&file, 1, UINT32_MAX, "Ring.");
    CHECK(test, preset_bench());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ACTION, ASK_BENCH_OWNER, case_args(1, ",\"what\":\"Ring\""),
                                     "Refused: this case has used every action number; nothing was changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_ADD_ACTION, CASES_SEEN_INVALID, 1, 0));
    CHECK(test, ask_bench_did(CASES_TOOL_ACTION, ASK_BENCH_OWNER, case_args(2, ",\"what\":\"Ring\"")));
}

CTEST_SUITE("cases_ask_entries", {"a_contributor_adds_entries_only_within_the_grant", t_a_contributor_adds_entries_only_within_the_grant},
            {"a_viewer_lists_the_entries_in_order", t_a_viewer_lists_the_entries_in_order},
            {"a_full_entry_table_refuses_and_keeps_every_entry", t_a_full_entry_table_refuses_and_keeps_every_entry},
            {"full_entry_texts_refuse_and_long_entries_page_one_by_one", t_full_entry_texts_refuse_and_long_entries_page_one_by_one},
            {"contributors_add_actions_and_viewers_may_not", t_contributors_add_actions_and_viewers_may_not},
            {"contributors_complete_actions_and_viewers_see_them", t_contributors_complete_actions_and_viewers_see_them},
            {"owners_open_an_action_again_and_rewrite_it", t_owners_open_an_action_again_and_rewrite_it},
            {"full_action_tables_refuse_and_keep_every_action", t_full_action_tables_refuse_and_keep_every_action},
            {"a_case_that_used_every_action_number_refuses_a_new_one", t_a_case_that_used_every_action_number_refuses_a_new_one})
