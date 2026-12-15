#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { AUDIT_ACTION_INDEX = 158, AUDIT_ACTIONS = 2, BANS_ACTION_INDEX = 157, FAMILIES = 20 };

static const declare_action audit_actions[AUDIT_ACTIONS] = {
    {.family = "cases", .name = "audit", .summary = "Who saw or changed the case files (owners).", .tool = "get_case_audit"},
    {.family = "cases", .name = "erase", .summary = "Erase a case or a profile for good (owners).", .tool = "erase_case_data"},
};

static void t_the_audit_actions_follow_the_file_actions(ctest_t *test) {
    CHECK_EQ_U64(test, AUDIT_ACTION_INDEX, BANS_ACTION_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[BANS_ACTION_INDEX].tool, "list_case_bans");
    for (uint32_t index = 0; index < AUDIT_ACTIONS; index++) {
        const declare_action *action = &front_table.actions[AUDIT_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, audit_actions[index].family);
        CHECK_EQ_STR(test, action->name, audit_actions[index].name);
        CHECK_EQ_STR(test, action->summary, audit_actions[index].summary);
        CHECK_EQ_STR(test, action->tool, audit_actions[index].tool);
    }
}

static void t_the_front_totals_end_with_the_audit_actions(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, FAMILIES);
    CHECK_EQ_U64(test, FRONT_ACTIONS, AUDIT_ACTION_INDEX + AUDIT_ACTIONS);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_f538_rows", {"the_audit_actions_follow_the_file_actions", t_the_audit_actions_follow_the_file_actions},
            {"the_front_totals_end_with_the_audit_actions", t_the_front_totals_end_with_the_audit_actions})
