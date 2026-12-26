#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { FILE_ACTION_INDEX = 147, FILE_ACTIONS = 11, SCHEMES_ACTION_INDEX = 146 };

static const declare_action file_actions[FILE_ACTIONS] = {
    {.family = "cases", .name = "set_person", .summary = "Set profile (owners).", .tool = "set_case_person"},
    {.family = "cases", .name = "person", .summary = "Read a profile.", .tool = "get_case_person"},
    {.family = "cases", .name = "people", .summary = "Profiles.", .tool = "list_case_people"},
    {.family = "cases", .name = "role", .summary = "Set role (owners).", .tool = "set_case_role"},
    {.family = "cases", .name = "relate", .summary = "Link cases (owners).", .tool = "relate_cases"},
    {.family = "cases", .name = "entry", .summary = "Add entry.", .tool = "add_case_entry"},
    {.family = "cases", .name = "entries", .summary = "Entries, oldest first.", .tool = "list_case_entries"},
    {.family = "cases", .name = "action", .summary = "Add or change action.", .tool = "set_case_action"},
    {.family = "cases", .name = "done", .summary = "Mark done.", .tool = "complete_case_action"},
    {.family = "cases", .name = "outcome", .summary = "Outcome, ban (owners).", .tool = "set_case_outcome"},
    {.family = "cases", .name = "bans", .summary = "Active bans.", .tool = "list_case_bans"},
};

static void t_the_file_actions_follow_the_scheme_actions(ctest_t *test) {
    CHECK_EQ_U64(test, FILE_ACTION_INDEX, SCHEMES_ACTION_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[SCHEMES_ACTION_INDEX].tool, "list_sales_schemes");
    for (uint32_t index = 0; index < FILE_ACTIONS; index++) {
        const declare_action *action = &front_table.actions[FILE_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, file_actions[index].family);
        CHECK_EQ_STR(test, action->name, file_actions[index].name);
        CHECK_EQ_STR(test, action->summary, file_actions[index].summary);
        CHECK_EQ_STR(test, action->tool, file_actions[index].tool);
    }
}

CTEST_SUITE("front_f537_rows", {"the_file_actions_follow_the_scheme_actions", t_the_file_actions_follow_the_scheme_actions})
