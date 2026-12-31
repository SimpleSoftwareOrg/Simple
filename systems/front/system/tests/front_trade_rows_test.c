#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/golden_rows.h"

enum { TRADE_FAMILY_INDEX = 15, TRADE_ACTION_INDEX = 99, TRADE_ACTIONS = 5, BACKFILL_ACTION_INDEX = 120, BACKFILL_ACTION_ROWS = 1,
       ATTEND_ACTION_INDEX = 131, ATTEND_ACTIONS = 3, SCHEME_ACTION_INDEX = 145, SCHEME_ACTIONS = 2,
       FREE_ACTION_INDEX = 246, FREE_ACTIONS = 1, TRADE_BIND_INDEX = 4, TRADE_SERVE_INSTANCE = 1 };

static void t_the_sales_family_row_is_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[TRADE_FAMILY_INDEX];
    CHECK_EQ_U64(test, TRADE_FAMILY_INDEX, FRONT_LEGACY_FAMILIES);
    CHECK_EQ_STR(test, family->name, "sales");
    CHECK_EQ_STR(test, family->title, "Sales detail");
    CHECK_EQ_STR(test, family->summary, "Sales per receipt and per product, from the point of sale. Reads, except set_entries, set_scheme and "
                 "set_free (immediate; they change only how visitors are counted) and backfill (runs in the background "
                 "without waiting; it only adds detail).");
    CHECK_EQ_U64(test, family->order, TRADE_FAMILY_INDEX);
}

static const declare_action sales_actions[TRADE_ACTIONS] = {
    {.family = "sales", .name = "status", .summary = "How much sales detail is kept.", .tool = "get_sales_status"},
    {.family = "sales", .name = "receipts", .summary = "One night's receipts with their lines.", .tool = "list_sales_receipts"},
    {.family = "sales", .name = "products", .summary = "Sales per product for a night or a range.", .tool = "list_sales_products"},
    {.family = "sales", .name = "categories", .summary = "Sales per category for a night or a range.", .tool = "list_sales_categories"},
    {.family = "sales", .name = "hours", .summary = "One night's sales hour by hour.", .tool = "list_sales_hours"},
};

static uint32_t sales_action_count(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < FRONT_ACTIONS; index++) {
        count += strcmp(front_table.actions[index].family, "sales") == 0 ? 1u : 0u;
    }
    return count;
}

static void t_the_sales_action_rows_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, TRADE_ACTION_INDEX, FRONT_LEGACY_ACTIONS);
    CHECK_EQ_U64(test, sales_action_count(), TRADE_ACTIONS + BACKFILL_ACTION_ROWS + ATTEND_ACTIONS + SCHEME_ACTIONS + FREE_ACTIONS);
    for (uint32_t index = 0; index < TRADE_ACTIONS; index++) {
        const declare_action *action = &front_table.actions[TRADE_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, sales_actions[index].family);
        CHECK_EQ_STR(test, action->name, sales_actions[index].name);
        CHECK_EQ_STR(test, action->summary, sales_actions[index].summary);
        CHECK_EQ_STR(test, action->tool, sales_actions[index].tool);
    }
}

static void t_the_backfill_action_follows_the_supply_rows(ctest_t *test) {
    const declare_action *action = &front_table.actions[BACKFILL_ACTION_INDEX];
    CHECK_EQ_STR(test, front_table.actions[BACKFILL_ACTION_INDEX - 1u].family, "supply");
    CHECK_EQ_STR(test, action->family, "sales");
    CHECK_EQ_STR(test, action->name, "backfill");
    CHECK_EQ_STR(test, action->summary, "Read past nights' receipt lines again from the point of sale.");
    CHECK_EQ_STR(test, action->tool, "backfill_sales_lines");
}

static const declare_action attend_actions[ATTEND_ACTIONS] = {
    {.family = "sales", .name = "attendance", .summary = "One night's visitors by entry price, with comps.", .tool = "list_sales_attendance"},
    {.family = "sales", .name = "nights", .summary = "Visitors and spend per visitor, night by night.", .tool = "list_sales_nights"},
    {.family = "sales", .name = "set_entries", .summary = "Add products to the entry products.", .tool = "set_sales_entries"},
};

static void t_the_attendance_actions_follow_the_article_actions(ctest_t *test) {
    CHECK_EQ_STR(test, front_table.actions[ATTEND_ACTION_INDEX - 1u].tool, "restore_knowhow_version");
    for (uint32_t index = 0; index < ATTEND_ACTIONS; index++) {
        const declare_action *action = &front_table.actions[ATTEND_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, attend_actions[index].family);
        CHECK_EQ_STR(test, action->name, attend_actions[index].name);
        CHECK_EQ_STR(test, action->summary, attend_actions[index].summary);
        CHECK_EQ_STR(test, action->tool, attend_actions[index].tool);
    }
}

static void t_the_scheme_actions_are_pinned(ctest_t *test) {
    const declare_action *first = &front_table.actions[SCHEME_ACTION_INDEX];
    CHECK_EQ_STR(test, first[0].family, "sales");
    CHECK_EQ_STR(test, first[0].name, "set_scheme");
    CHECK_EQ_STR(test, first[0].tool, "set_sales_scheme");
    CHECK_EQ_STR(test, first[1].family, "sales");
    CHECK_EQ_STR(test, first[1].name, "schemes");
    CHECK_EQ_STR(test, first[1].tool, "list_sales_schemes");
}

static void t_the_free_action_follows_the_screens_rows(ctest_t *test) {
    const declare_action *action = &front_table.actions[FREE_ACTION_INDEX];
    CHECK_EQ_STR(test, front_table.actions[FREE_ACTION_INDEX - 1u].family, "screens");
    CHECK_EQ_STR(test, action->family, "sales");
    CHECK_EQ_STR(test, action->name, "set_free");
    CHECK_EQ_STR(test, action->summary, "Set free entrances entered by hand for a night.");
    CHECK_EQ_STR(test, action->tool, "set_free_entrances");
}

static void t_the_trade_serve_bind_is_slot_5_to_call_request_5(ctest_t *test) {
    const ev_instance *serve = &front_system.subsystems[0].instances[TRADE_SERVE_INSTANCE];
    CHECK_EQ_U64(test, TRADE_BIND_INDEX, FRONT_LEGACY_SERVE_BINDS);
    CHECK(test, serve->bind_count > TRADE_BIND_INDEX);
    if (serve->bind_count <= TRADE_BIND_INDEX) return;
    CHECK_EQ_U64(test, serve->binds[TRADE_BIND_INDEX].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + 4u);
    CHECK_EQ_U64(test, serve->binds[TRADE_BIND_INDEX].kind, MCP_CALL_REQUEST_5);
}

CTEST_SUITE("front_trade_rows", {"the_sales_family_row_is_pinned", t_the_sales_family_row_is_pinned},
            {"the_backfill_action_follows_the_supply_rows", t_the_backfill_action_follows_the_supply_rows},
            {"the_attendance_actions_follow_the_article_actions", t_the_attendance_actions_follow_the_article_actions},
            {"the_scheme_actions_are_pinned", t_the_scheme_actions_are_pinned},
            {"the_free_action_follows_the_screens_rows", t_the_free_action_follows_the_screens_rows},
            {"the_sales_action_rows_are_pinned", t_the_sales_action_rows_are_pinned},
            {"the_trade_serve_bind_is_slot_5_to_call_request_5", t_the_trade_serve_bind_is_slot_5_to_call_request_5})
