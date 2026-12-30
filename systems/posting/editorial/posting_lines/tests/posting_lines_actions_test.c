#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

static char actions_test_room[512];

static uint8_t actions_test_run_seq(const char *seq) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = actions_test_room, .cap = sizeof actions_test_room - 1u, .parts = &parts};
    for (size_t idx = 0u; seq[idx] != '\0'; idx++) {
        char step = seq[idx];
        if (step == 'd') posting_view_buf_part_cstr(&buf, POSTING_PART_DO, "do: ", "step");
        else if (step == 'a') posting_view_buf_mark_step(&buf, "approve");
        else if (step == 'w') posting_view_buf_mark_step(&buf, "withdraw");
        else if (step == 'n') posting_view_buf_mark_step(&buf, "none");
        else if (step == 'o') posting_view_buf_part_cstr(&buf, POSTING_PART_OTHER, "other: ", "note");
    }
    return parts.against_yes;
}

static void t_action_table_verdicts(ctest_t *test) {
    static const char *const no_words[] = {
        "channel_set", "clear", "complete_challenge", "desk_claim", "fix_desk_content",
        "manual_posted", "manual_skip", "none", "refresh_auth", "reject", "resolve", "review",
        "route_ids_set", "rule_set", "schedule", "show", "switch_set", "withdraw"};
    CHECK_EQ_U64(test, posting_lines_action_count(), 20u);
    CHECK_EQ_U64(test, posting_lines_action_verdict_cstr("approve"), POSTING_ACTION_YES);
    CHECK_EQ_U64(test, posting_lines_action_verdict_cstr("edit"), POSTING_ACTION_ONLY_IF_SAID);
    for (size_t idx = 0u; idx < sizeof no_words / sizeof no_words[0]; idx++) {
        CHECK_EQ_U64(test, posting_lines_action_verdict_cstr(no_words[idx]), POSTING_ACTION_NO);
    }
    CHECK_EQ_U64(test, posting_lines_action_verdict_cstr("bogus_action"), POSTING_ACTION_UNKNOWN);
    CHECK_EQ_U64(test, posting_lines_action_verdict_cstr(""), POSTING_ACTION_UNKNOWN);
    CHECK_EQ_U64(test, posting_lines_action_verdict_cstr(NULL), POSTING_ACTION_UNKNOWN);
    CHECK_EQ_U64(test, posting_lines_action_verdict((core_str_t){NULL, 0u}), POSTING_ACTION_UNKNOWN);
    CHECK(test, posting_lines_action_at(0u) != NULL);
    CHECK(test, posting_lines_action_at(20u) == NULL);
}

static void t_mark_orders(ctest_t *test) {
    static const char *const for_seqs[] = {"da", "dada", "daoa"};
    static const char *const against_seqs[] = {
        "dadw", "dwda", "daw", "dwa", "dd", "dda", "dadda", "dn", "dadoa"};
    for (size_t idx = 0u; idx < sizeof for_seqs / sizeof for_seqs[0]; idx++) {
        CHECK_EQ_U64(test, actions_test_run_seq(for_seqs[idx]), POSTING_STEP_FOR_YES);
    }
    for (size_t idx = 0u; idx < sizeof against_seqs / sizeof against_seqs[0]; idx++) {
        CHECK(test, actions_test_run_seq(against_seqs[idx]) != POSTING_STEP_FOR_YES);
    }
    CHECK_EQ_U64(test, actions_test_run_seq("d"), POSTING_STEP_UNDECIDED);
}

static void t_decide_yes_action_flags(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = actions_test_room, .cap = sizeof actions_test_room - 1u, .parts = &parts};
    posting_lines_yes_ask ask = {.parts = &parts, .can_approve = 1u};
    posting_lines_yes_out out;
    posting_view_buf_part_cstr(&buf, POSTING_PART_ACTION, " action=", "approve");
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.set_unread, 1u);
    parts = (posting_parts){0};
    posting_view_buf_mark_action(&buf, "withdraw");
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.set_unread, 0u);
    CHECK_EQ_U64(test, out.fill_needs_from_refused, 1u);
    parts = (posting_parts){0};
    posting_view_buf_mark_action(&buf, "bogus");
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.set_unread, 1u);
    parts = (posting_parts){0};
    posting_view_buf_mark_online(&buf, "resolve");
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.fill_needs_from_online, 1u);
}

static void t_decide_yes_list_and_edit(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = actions_test_room, .cap = sizeof actions_test_room - 1u, .parts = &parts};
    posting_lines_yes_ask ask = {.parts = &parts, .list_action = "edit", .can_approve = 1u};
    posting_lines_yes_out out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.fill_step_from_list, 1u);
    posting_view_buf_mark_said_approve(&buf);
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 1u);
    CHECK_EQ_U64(test, out.fill_step_from_list, 0u);
    ask.list_action = "withdraw";
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.fill_step_from_list, 1u);
    ask.list_action = "unknown_word";
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.set_unread, 1u);
    CHECK_EQ_STR(test, posting_lines_too_late_todo(), "nothing, this row ends with the event");
    parts = (posting_parts){0};
    posting_view_buf_part_cstr(&buf, POSTING_PART_ACTION, " action=", "withdraw");
    posting_view_buf_part_cstr(&buf, POSTING_PART_DO, "do: ", "approve it");
    posting_view_buf_mark_step(&buf, "approve");
    ask = (posting_lines_yes_ask){.parts = &parts, .can_approve = 1u, .has_step = 1u};
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 1u);
    CHECK_EQ_U64(test, out.set_unread, 0u);
}

static void t_decide_yes_replaces_soft_needs(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = actions_test_room, .cap = sizeof actions_test_room - 1u, .parts = &parts};
    posting_lines_yes_ask ask = {.parts = &parts, .can_approve = 1u, .has_step = 1u, .has_needs = 1u};
    posting_lines_yes_out out;
    posting_view_buf_part_cstr(&buf, POSTING_PART_DO, "do: ", "approve it");
    posting_view_buf_mark_step(&buf, "approve");
    posting_view_buf_mark_online(&buf, "resolve");
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.fill_needs_from_online, 1u);
    posting_view_buf_mark_action(&buf, "withdraw");
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.fill_needs_from_refused, 1u);
    CHECK_EQ_U64(test, out.fill_needs_from_online, 0u);
    parts = (posting_parts){0};
    posting_view_buf_part_cstr(&buf, POSTING_PART_DO, "do: ", "approve it");
    posting_view_buf_mark_step(&buf, "approve");
    ask.list_action = "withdraw";
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    CHECK_EQ_U64(test, out.fill_needs_from_list, 1u);
    ask.can_approve = 0u;
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.fill_needs_from_list, 0u);
}

static void t_action_named_lookup(ctest_t *test) {
    size_t count = posting_lines_action_count();
    for (size_t idx = 0u; idx < count; idx++) {
        const char *name = posting_lines_action_at(idx);
        CHECK(test, posting_lines_action_named(core_str_from_cstr(name)) == name);
    }
    CHECK(test, posting_lines_action_named(core_str_from_cstr("approv")) == NULL);
    CHECK(test, posting_lines_action_named(core_str_from_cstr("approves")) == NULL);
    CHECK(test, posting_lines_action_named(core_str_from_cstr("withdr")) == NULL);
    CHECK(test, posting_lines_action_named(core_str_from_cstr("withdraws")) == NULL);
    CHECK(test, posting_lines_action_named(core_str_from_cstr("")) == NULL);
    CHECK(test, posting_lines_action_named((core_str_t){NULL, 0u}) == NULL);
    CHECK(test, posting_lines_action_named((core_str_t){NULL, 4u}) == NULL);
}

CTEST_SUITE("posting_lines_actions",
            {"action_table_verdicts", t_action_table_verdicts},
            {"action_named_lookup", t_action_named_lookup},
            {"mark_orders", t_mark_orders},
            {"decide_yes_action_flags", t_decide_yes_action_flags},
            {"decide_yes_list_and_edit", t_decide_yes_list_and_edit},
            {"decide_yes_replaces_soft_needs", t_decide_yes_replaces_soft_needs})
