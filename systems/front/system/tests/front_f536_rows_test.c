#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { CASES_FAMILY_INDEX = 19, CASES_ACTION_INDEX = 139, CASES_ACTIONS = 6, READ_ACTION_INDEX = 138 };

static const declare_action cases_actions[CASES_ACTIONS] = {
    {.family = "cases", .name = "open", .summary = "Open a new case file (owners).", .tool = "open_case"},
    {.family = "cases", .name = "get", .summary = "Read a case you may see.", .tool = "get_case"},
    {.family = "cases", .name = "list", .summary = "The cases you may see, newest first.", .tool = "list_cases"},
    {.family = "cases", .name = "grant", .summary = "Let a person view or add to a case (owners).", .tool = "grant_case_access"},
    {.family = "cases", .name = "revoke", .summary = "End a person's access to a case (owners).", .tool = "revoke_case_access"},
    {.family = "cases", .name = "status", .summary = "How full the case files are; a warning from 80%.", .tool = "get_cases_status"},
};

static void t_the_cases_family_row_is_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[CASES_FAMILY_INDEX];
    CHECK_EQ_STR(test, front_table.families[CASES_FAMILY_INDEX - 1u].name, "supply");
    CHECK_EQ_STR(test, family->name, "cases");
    CHECK_EQ_STR(test, family->title, "Case files");
    CHECK_EQ_STR(test, family->summary, "Incident case files, kept indefinitely: owners and the people they grant.");
    CHECK_EQ_U64(test, family->order, CASES_FAMILY_INDEX);
}

static void t_the_cases_actions_follow_the_mark_actions(ctest_t *test) {
    CHECK_EQ_U64(test, CASES_ACTION_INDEX, READ_ACTION_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[READ_ACTION_INDEX].tool, "mark_knowhow_read");
    for (uint32_t index = 0; index < CASES_ACTIONS; index++) {
        const declare_action *action = &front_table.actions[CASES_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, cases_actions[index].family);
        CHECK_EQ_STR(test, action->name, cases_actions[index].name);
        CHECK_EQ_STR(test, action->summary, cases_actions[index].summary);
        CHECK_EQ_STR(test, action->tool, cases_actions[index].tool);
    }
}

static void t_the_front_totals_end_with_the_cases_rows(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, CASES_FAMILY_INDEX + 1u);
    CHECK_EQ_U64(test, FRONT_ACTIONS, CASES_ACTION_INDEX + CASES_ACTIONS);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_f536_rows", {"the_cases_family_row_is_pinned", t_the_cases_family_row_is_pinned},
            {"the_cases_actions_follow_the_mark_actions", t_the_cases_actions_follow_the_mark_actions},
            {"the_front_totals_end_with_the_cases_rows", t_the_front_totals_end_with_the_cases_rows})
