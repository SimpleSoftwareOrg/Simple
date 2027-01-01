#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

enum {
    SCREENS_FAMILY_INDEX = 22,
    SCREENS_ACTION_INDEX = 238,
    SCREENS_ACTION_COUNT = 8,
    SCREENS_BIND_INDEX = 8,
    SCREENS_SERVE_INSTANCE = 1
};

static const char *const screens_tools[SCREENS_ACTION_COUNT] = {
    "list_screens", "show_screen", "get_screens_guide", "try_screen", "keep_screen", "undo_screen", "get_screen_history", "drop_screen_try"};

static const char *const screens_actions[SCREENS_ACTION_COUNT] = {"list", "show", "guide", "try", "keep", "undo", "history", "drop"};

static void front_screens_rows_family_pinned(ctest_t *test) {
    const declare_family *family = &front_table.families[SCREENS_FAMILY_INDEX];
    CHECK_EQ_STR(test, front_table.families[SCREENS_FAMILY_INDEX - 1u].name, "inbox");
    CHECK_EQ_STR(test, family->name, "screens");
    CHECK_EQ_STR(test, family->title, "Web screens");
    CHECK_EQ_U64(test, family->order, SCREENS_FAMILY_INDEX);
}

static void front_screens_rows_actions_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, front_table.actions[SCREENS_ACTION_INDEX - 1u].family, "money");
    for (uint32_t index = 0; index < SCREENS_ACTION_COUNT; index++) {
        const declare_action *action = &front_table.actions[SCREENS_ACTION_INDEX + index];
        CHECK_EQ_STR(test, action->family, "screens");
        CHECK_EQ_STR(test, action->name, screens_actions[index]);
        CHECK_EQ_STR(test, action->tool, screens_tools[index]);
    }
}

static void front_screens_rows_bind_pinned(ctest_t *test) {
    const ev_instance *serve = &front_system.subsystems[0].instances[SCREENS_SERVE_INSTANCE];
    CHECK_EQ_U64(test, FRONT_SERVE_BINDS, SCREENS_BIND_INDEX + 1u);
    CHECK_EQ_U64(test, serve->bind_count, FRONT_SERVE_BINDS + FRONT_BLOB_BINDS);
    if (serve->bind_count <= SCREENS_BIND_INDEX) return;
    CHECK_EQ_U64(test, serve->binds[SCREENS_BIND_INDEX].slot, MCPSERVE_ENVELOPE_SLOT_FIRST + 8u);
    CHECK_EQ_U64(test, serve->binds[SCREENS_BIND_INDEX].kind, MCP_CALL_REQUEST_9);
}

static void front_screens_rows_totals_pinned(ctest_t *test) {
    const declare_action *night_costs = &front_table.actions[SCREENS_ACTION_INDEX + SCREENS_ACTION_COUNT];
    const declare_action *fill_costs = &front_table.actions[SCREENS_ACTION_INDEX + SCREENS_ACTION_COUNT + 2u];
    const declare_action *answer_gap = &front_table.actions[SCREENS_ACTION_INDEX + SCREENS_ACTION_COUNT + 3u];
    CHECK_EQ_U64(test, FRONT_FAMILIES, 23);
    CHECK_EQ_U64(test, FRONT_ACTIONS, 250);
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
    CHECK_EQ_STR(test, night_costs->family, "money");
    CHECK_EQ_STR(test, night_costs->name, "set_night_costs");
    CHECK_EQ_STR(test, night_costs->tool, "set_night_costs");
    CHECK_EQ_STR(test, night_costs->summary, "Several costs of one night at once (owners).");
    CHECK_EQ_STR(test, fill_costs->family, "money");
    CHECK_EQ_STR(test, fill_costs->name, "fill_costs");
    CHECK_EQ_STR(test, fill_costs->tool, "fill_costs");
    CHECK_EQ_STR(test, answer_gap->family, "money");
    CHECK_EQ_STR(test, answer_gap->name, "answer_cost_gap");
    CHECK_EQ_STR(test, answer_gap->tool, "answer_cost_gap");
}

CTEST_SUITE("front_screens_rows",
            {"family_pinned", front_screens_rows_family_pinned},
            {"actions_pinned", front_screens_rows_actions_pinned},
            {"bind_pinned", front_screens_rows_bind_pinned},
            {"totals_pinned", front_screens_rows_totals_pinned})
