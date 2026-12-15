#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { SUPPLY_FAMILY_INDEX = 18, F534_ACTION_INDEX = 134, F534_ACTIONS = 5, ENTRIES_ACTION_INDEX = 133 };

static const declare_action knowhow_actions[F534_ACTIONS] = {
    {.family = "knowhow", .name = "link", .summary = "Link an article to another (owners).", .tool = "link_knowhow_articles"},
    {.family = "knowhow", .name = "check", .summary = "Mark an article checked today (owners).", .tool = "check_knowhow_article"},
    {.family = "knowhow", .name = "archive", .summary = "Archive an article or bring it back (owners).", .tool = "archive_knowhow_article"},
    {.family = "knowhow", .name = "require", .summary = "Set who must read an article (owners).", .tool = "require_knowhow_reading"},
    {.family = "knowhow", .name = "read", .summary = "Mark an article read.", .tool = "mark_knowhow_read"},
};

static void t_the_mark_actions_follow_the_attendance_actions(ctest_t *test) {
    CHECK_EQ_U64(test, F534_ACTION_INDEX, ENTRIES_ACTION_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[ENTRIES_ACTION_INDEX].tool, "set_sales_entries");
    for (uint32_t index = 0; index < F534_ACTIONS; index++) {
        const declare_action *action = &front_table.actions[F534_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, knowhow_actions[index].family);
        CHECK_EQ_STR(test, action->name, knowhow_actions[index].name);
        CHECK_EQ_STR(test, action->summary, knowhow_actions[index].summary);
        CHECK_EQ_STR(test, action->tool, knowhow_actions[index].tool);
    }
}

static void t_the_front_totals_end_with_the_mark_actions(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, SUPPLY_FAMILY_INDEX + 1u);
    CHECK_EQ_U64(test, FRONT_ACTIONS, F534_ACTION_INDEX + F534_ACTIONS);
    CHECK_EQ_STR(test, front_table.families[FRONT_FAMILIES - 1u].name, "supply");
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_f534_rows", {"the_mark_actions_follow_the_attendance_actions", t_the_mark_actions_follow_the_attendance_actions},
            {"the_front_totals_end_with_the_mark_actions", t_the_front_totals_end_with_the_mark_actions})
