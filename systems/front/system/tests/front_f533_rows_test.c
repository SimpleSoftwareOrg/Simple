#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"

enum { SUPPLY_FAMILY_INDEX = 18, F533_ACTION_INDEX = 124, F533_ACTIONS = 7, RESTOCK_ORDER_INDEX = 123 };

static const declare_action knowhow_actions[F533_ACTIONS] = {
    {.family = "knowhow", .name = "create", .summary = "Write a new article (owners).", .tool = "create_knowhow_article"},
    {.family = "knowhow", .name = "update", .summary = "Make a new version of an article (owners).", .tool = "update_knowhow_article"},
    {.family = "knowhow", .name = "get", .summary = "Read an article or an earlier version.", .tool = "get_knowhow_article"},
    {.family = "knowhow", .name = "list", .summary = "The articles, by category or tag.", .tool = "list_knowhow_articles"},
    {.family = "knowhow", .name = "search", .summary = "Find a text in the articles.", .tool = "search_knowhow"},
    {.family = "knowhow", .name = "history", .summary = "An article's versions and who changed them.", .tool = "get_knowhow_history"},
    {.family = "knowhow", .name = "restore", .summary = "Bring back an earlier version (owners).", .tool = "restore_knowhow_version"},
};

static void t_the_article_actions_follow_the_restock_actions(ctest_t *test) {
    CHECK_EQ_U64(test, F533_ACTION_INDEX, RESTOCK_ORDER_INDEX + 1u);
    CHECK_EQ_STR(test, front_table.actions[RESTOCK_ORDER_INDEX].tool, "get_restock_order");
    for (uint32_t index = 0; index < F533_ACTIONS; index++) {
        const declare_action *action = &front_table.actions[F533_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, knowhow_actions[index].family);
        CHECK_EQ_STR(test, action->name, knowhow_actions[index].name);
        CHECK_EQ_STR(test, action->summary, knowhow_actions[index].summary);
        CHECK_EQ_STR(test, action->tool, knowhow_actions[index].tool);
    }
}

static void t_the_front_totals_end_with_the_article_actions(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FAMILIES, SUPPLY_FAMILY_INDEX + 1u);
    CHECK_EQ_U64(test, FRONT_ACTIONS, F533_ACTION_INDEX + F533_ACTIONS);
    CHECK_EQ_STR(test, front_table.families[FRONT_FAMILIES - 1u].name, "supply");
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
}

CTEST_SUITE("front_f533_rows", {"the_article_actions_follow_the_restock_actions", t_the_article_actions_follow_the_restock_actions},
            {"the_front_totals_end_with_the_article_actions", t_the_front_totals_end_with_the_article_actions})
