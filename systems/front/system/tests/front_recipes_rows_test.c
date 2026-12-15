#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/golden_rows.h"

enum { HOUSE_FAMILY_INDEX = 16, RECIPES_FAMILY_INDEX = 17, HOUSE_ACTION_FIRST = 104, HOUSE_ACTION_COUNT = 1, RECIPES_ACTION_FIRST = 105,
       RECIPES_ACTION_COUNT = 7 };

static void t_the_recipes_family_row_is_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[RECIPES_FAMILY_INDEX];
    CHECK_EQ_U64(test, RECIPES_FAMILY_INDEX, HOUSE_FAMILY_INDEX + 1u);
    CHECK_EQ_U64(test, FRONT_FAMILIES, RECIPES_FAMILY_INDEX + 1u);
    CHECK_EQ_STR(test, family->name, "recipes");
    CHECK_EQ_STR(test, family->title, "Recipes and stock");
    CHECK_EQ_STR(test, family->summary,
                 "What each sold menu product drains from stock (ml or pieces), and the bottle or pack size of each stock item. "
                 "Changes are immediate.");
    CHECK_EQ_U64(test, family->order, RECIPES_FAMILY_INDEX);
}

static void t_the_recipes_action_rows_are_pinned(ctest_t *test) {
    static const char *const names[RECIPES_ACTION_COUNT] = {"list", "get", "set", "remove", "set_size", "missing", "drain"};
    static const char *const tools[RECIPES_ACTION_COUNT] = {"list_recipes",  "get_recipe",           "set_recipe",
                                                            "remove_recipe", "set_stock_size",       "list_missing_recipes",
                                                            "get_stock_drain"};
    static const char *const summaries[RECIPES_ACTION_COUNT] = {
        "Menu products with their recipes; stock items with their sizes.", "One product's recipe, or one stock item's size.",
        "Set what one sold product drains from stock.", "Remove a product's recipe.", "Set a stock item's bottle or pack size.",
        "Products sold on some nights that have no recipe, with quantities.",
        "What some nights' sales drained from stock, in bottles or packs."};
    CHECK_EQ_U64(test, RECIPES_ACTION_FIRST, HOUSE_ACTION_FIRST + HOUSE_ACTION_COUNT);
    CHECK_EQ_U64(test, FRONT_ACTIONS, RECIPES_ACTION_FIRST + RECIPES_ACTION_COUNT);
    for (uint16_t index = 0; index < RECIPES_ACTION_COUNT; index++) {
        const declare_action *action = &front_table.actions[RECIPES_ACTION_FIRST + index];
        CHECK_EQ_STR(test, action->family, "recipes");
        CHECK_EQ_STR(test, action->name, names[index]);
        CHECK_EQ_STR(test, action->summary, summaries[index]);
        CHECK_EQ_STR(test, action->tool, tools[index]);
    }
}

CTEST_SUITE("front_recipes_rows", {"the_recipes_family_row_is_pinned", t_the_recipes_family_row_is_pinned},
            {"the_recipes_action_rows_are_pinned", t_the_recipes_action_rows_are_pinned})
