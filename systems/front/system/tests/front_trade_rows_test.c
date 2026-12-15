#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/golden_rows.h"

enum { TRADE_FAMILY_INDEX = 15, TRADE_ACTION_INDEX = 99, TRADE_BIND_INDEX = 4, TRADE_SERVE_INSTANCE = 1 };

static void t_the_sales_family_row_is_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[TRADE_FAMILY_INDEX];
    CHECK_EQ_U64(test, TRADE_FAMILY_INDEX, FRONT_LEGACY_FAMILIES);
    CHECK_EQ_STR(test, family->name, "sales");
    CHECK_EQ_STR(test, family->title, "Sales detail");
    CHECK_EQ_STR(test, family->summary, "Sales per receipt and per product, from the point of sale. Read-only.");
    CHECK_EQ_U64(test, family->order, TRADE_FAMILY_INDEX);
}

static void t_the_sales_status_action_row_is_pinned(ctest_t *test) {
    const declare_action *action = &front_table.actions[TRADE_ACTION_INDEX];
    CHECK_EQ_U64(test, TRADE_ACTION_INDEX, FRONT_LEGACY_ACTIONS);
    CHECK_EQ_STR(test, action->family, "sales");
    CHECK_EQ_STR(test, action->name, "status");
    CHECK_EQ_STR(test, action->summary, "How much sales detail is kept.");
    CHECK_EQ_STR(test, action->tool, "get_sales_status");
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
            {"the_sales_status_action_row_is_pinned", t_the_sales_status_action_row_is_pinned},
            {"the_trade_serve_bind_is_slot_5_to_call_request_5", t_the_trade_serve_bind_is_slot_5_to_call_request_5})
