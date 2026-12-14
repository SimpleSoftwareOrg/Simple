#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/golden_rows.h"

enum { HOUSE_FAMILY_INDEX = 16, HOUSE_ACTION_INDEX = 104, TRADE_ACTION_ROWS = 5, HOUSE_BIND_INDEX = 5, HOUSE_SERVE_INSTANCE = 1 };

static void t_the_knowhow_family_row_is_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[HOUSE_FAMILY_INDEX];
    CHECK_EQ_U64(test, HOUSE_FAMILY_INDEX, FRONT_LEGACY_FAMILIES + 1u);
    CHECK_EQ_U64(test, FRONT_FAMILIES, HOUSE_FAMILY_INDEX + 1u);
    CHECK_EQ_STR(test, family->name, "knowhow");
    CHECK_EQ_STR(test, family->title, "Know-how");
    CHECK_EQ_STR(test, family->summary, "The venue's how-to articles for staff and owners. Not open yet: shows what has arrived.");
    CHECK_EQ_U64(test, family->order, HOUSE_FAMILY_INDEX);
}

static void t_the_knowhow_status_action_row_is_pinned(ctest_t *test) {
    const declare_action *action = &front_table.actions[HOUSE_ACTION_INDEX];
    CHECK_EQ_U64(test, HOUSE_ACTION_INDEX, FRONT_LEGACY_ACTIONS + TRADE_ACTION_ROWS);
    CHECK_EQ_U64(test, FRONT_ACTIONS, HOUSE_ACTION_INDEX + 1u);
    CHECK_EQ_STR(test, action->family, "knowhow");
    CHECK_EQ_STR(test, action->name, "status");
    CHECK_EQ_STR(test, action->summary, "Whether the know-how base is open and what it has received.");
    CHECK_EQ_STR(test, action->tool, "get_knowhow_status");
}

static void t_the_house_serve_bind_is_slot_6_to_call_request_6(ctest_t *test) {
    const ev_instance *serve = &front_system.subsystems[0].instances[HOUSE_SERVE_INSTANCE];
    CHECK_EQ_U64(test, HOUSE_BIND_INDEX, FRONT_LEGACY_SERVE_BINDS + 1u);
    CHECK_EQ_U64(test, FRONT_SERVE_BINDS, HOUSE_BIND_INDEX + 1u);
    CHECK_EQ_U64(test, serve->bind_count, FRONT_SERVE_BINDS + FRONT_BLOB_BINDS);
    if (serve->bind_count <= HOUSE_BIND_INDEX) return;
    CHECK_EQ_U64(test, serve->binds[HOUSE_BIND_INDEX].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + 5u);
    CHECK_EQ_U64(test, serve->binds[HOUSE_BIND_INDEX].kind, MCP_CALL_REQUEST_6);
}

CTEST_SUITE("front_house_rows", {"the_knowhow_family_row_is_pinned", t_the_knowhow_family_row_is_pinned},
            {"the_knowhow_status_action_row_is_pinned", t_the_knowhow_status_action_row_is_pinned},
            {"the_house_serve_bind_is_slot_6_to_call_request_6", t_the_house_serve_bind_is_slot_6_to_call_request_6})
