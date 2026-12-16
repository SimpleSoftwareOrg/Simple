#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { EXPORT_ACTION_INDEX = 160, EXPORT_ACTIONS = 1, FAMILIES = 20 };

static void t_the_export_action_follows_erase(ctest_t *test) {
    const declare_action *action = &front_table.actions[EXPORT_ACTION_INDEX];
    CHECK_EQ_STR(test, front_table.actions[EXPORT_ACTION_INDEX - 1].tool, "erase_case_data");
    CHECK_EQ_STR(test, action->family, "cases");
    CHECK_EQ_STR(test, action->name, "export");
    CHECK_EQ_STR(test, action->summary, "Make a case's text file for the police (owners).");
    CHECK_EQ_STR(test, action->tool, "export_case");
}

static void t_the_front_totals_end_with_the_export_action(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, FAMILIES);
    CHECK_EQ_U64(test, FRONT_ACTIONS, EXPORT_ACTION_INDEX + EXPORT_ACTIONS);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_f540_rows", {"the_export_action_follows_erase", t_the_export_action_follows_erase},
            {"the_front_totals_end_with_the_export_action", t_the_front_totals_end_with_the_export_action})
