#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { FILE_ACTION_INDEX = 147, FILE_ACTIONS = 11, SCHEMES_ACTION_INDEX = 146 };

static const declare_action file_actions[FILE_ACTIONS] = {
    {.family = "cases", .name = "set_person", .summary = "Make or change an alias profile (owners).", .tool = "set_case_person"},
    {.family = "cases", .name = "person", .summary = "Read a profile you may see.", .tool = "get_case_person"},
    {.family = "cases", .name = "people", .summary = "The profiles you may see.", .tool = "list_case_people"},
    {.family = "cases", .name = "role", .summary = "Set a profile's role in a case (owners).", .tool = "set_case_role"},
    {.family = "cases", .name = "relate", .summary = "Link two cases or unlink them (owners).", .tool = "relate_cases"},
    {.family = "cases", .name = "entry", .summary = "Add a text entry to a case you may add to.", .tool = "add_case_entry"},
    {.family = "cases", .name = "entries", .summary = "Read a case's entries, oldest first.", .tool = "list_case_entries"},
    {.family = "cases", .name = "action", .summary = "Add or change an action of a case.", .tool = "set_case_action"},
    {.family = "cases", .name = "done", .summary = "Mark a case action done or open again.", .tool = "complete_case_action"},
    {.family = "cases", .name = "outcome", .summary = "Record an outcome or a door ban (owners).", .tool = "set_case_outcome"},
    {.family = "cases", .name = "bans", .summary = "The door bans active this club night.", .tool = "list_case_bans"},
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

static void t_the_front_totals_end_with_the_file_actions(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_ACTIONS, FILE_ACTION_INDEX + FILE_ACTIONS);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_f537_rows", {"the_file_actions_follow_the_scheme_actions", t_the_file_actions_follow_the_scheme_actions},
            {"the_front_totals_end_with_the_file_actions", t_the_front_totals_end_with_the_file_actions})
