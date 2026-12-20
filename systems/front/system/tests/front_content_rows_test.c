#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { CONTENT_ACTION_INDEX = 160, CONTENT_ACTIONS = 1, ERASE_ACTION_INDEX = 159, FAMILIES = 20 };

static const declare_action content_action = {
    .family = "calendar",
    .name = "content",
    .summary = "One event in full: DJs, descriptions, dress code, tickets, image references and cut marks.",
    .tool = "get_event_content",
};

static void t_the_content_action_follows_the_audit_actions(ctest_t *test) {
    const declare_action *action = &front_table.actions[CONTENT_ACTION_INDEX];
    CHECK_EQ_U64(test, CONTENT_ACTION_INDEX, ERASE_ACTION_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[ERASE_ACTION_INDEX].tool, "erase_case_data");
    CHECK_EQ_STR(test, action->family, content_action.family);
    CHECK_EQ_STR(test, action->name, content_action.name);
    CHECK_EQ_STR(test, action->summary, content_action.summary);
    CHECK_EQ_STR(test, action->tool, content_action.tool);
}

static void t_the_front_totals_end_with_the_content_action(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, FAMILIES);
    CHECK_EQ_U64(test, FRONT_ACTIONS, CONTENT_ACTION_INDEX + CONTENT_ACTIONS);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_content_rows",
            {"the_content_action_follows_the_audit_actions", t_the_content_action_follows_the_audit_actions},
            {"the_front_totals_end_with_the_content_action", t_the_front_totals_end_with_the_content_action})
