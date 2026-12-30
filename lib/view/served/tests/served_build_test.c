#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/served/tests/kit.h"

enum { SYSTEM_TWO = 1u << 2, SYSTEM_THREE = 1u << 3 };

static bool tool_is(uint32_t toolset, uint32_t tool, const char *name) {
    const mcp_server_t *server = kit_server();
    if (toolset >= server->n_toolsets || tool >= server->toolsets[toolset].n_tools) return false;
    return core_str_eq(server->toolsets[toolset].tools[tool].name, core_str_from_cstr(name));
}

static bool action_is(uint32_t family, uint32_t action, const char *name) {
    const mcp_server_t *server = kit_server();
    if (family >= server->n_families || action >= server->families[family].n_actions) return false;
    return core_str_eq(server->families[family].actions[action].name, core_str_from_cstr(name));
}

static bool family_is(uint32_t family, const char *name) {
    const mcp_server_t *server = kit_server();
    return family < server->n_families && core_str_eq(server->families[family].name, core_str_from_cstr(name));
}

static bool everything(void) {
    return served_kit_build(SERVED_EVERY_SYSTEM, SERVED_EVERY_ACTION);
}

static void t_tools_are_sorted_by_address_and_row(ctest_t *test) {
    kit_shop();
    CHECK(test, everything());
    CHECK_EQ_U64(test, kit_server()->n_toolsets, 3);
    CHECK(test, tool_is(0, 0, "bell_hang"));
    CHECK(test, tool_is(0, 1, "bell_ring"));
    CHECK(test, tool_is(1, 0, "door_open"));
    CHECK(test, tool_is(2, 0, "lamp_light"));
}

static void t_families_are_sorted_by_order_then_slot(ctest_t *test) {
    kit_shop();
    CHECK(test, everything());
    CHECK_EQ_U64(test, kit_server()->n_families, 3);
    CHECK(test, family_is(0, "bells"));
    CHECK(test, family_is(1, "doors"));
    CHECK(test, family_is(2, "lamps"));
    CHECK(test, action_is(0, 0, "ring"));
    CHECK(test, action_is(0, 1, "hang"));
}

static void t_a_system_that_is_not_asked_for_is_left_out(ctest_t *test) {
    kit_shop();
    CHECK(test, served_kit_build(SYSTEM_THREE, SERVED_EVERY_ACTION));
    CHECK_EQ_U64(test, kit_server()->n_toolsets, 1);
    CHECK(test, tool_is(0, 0, "lamp_light"));
    CHECK_EQ_U64(test, kit_server()->n_families, 1);
    CHECK(test, family_is(0, "lamps"));
    CHECK(test, served_kit_build(0, SERVED_EVERY_ACTION));
    CHECK_EQ_U64(test, kit_server()->n_toolsets + kit_server()->n_families, 0);
}

static void t_actions_past_the_count_are_left_out(ctest_t *test) {
    kit_shop();
    CHECK(test, served_kit_build(SERVED_EVERY_SYSTEM, 2));
    CHECK_EQ_U64(test, kit_server()->n_families, 2);
    CHECK(test, action_is(0, 0, "ring"));
    CHECK(test, !action_is(0, 1, "hang"));
    CHECK(test, family_is(1, "lamps"));
    CHECK(test, served_kit_build(SERVED_EVERY_SYSTEM, 0));
    CHECK_EQ_U64(test, kit_server()->n_toolsets + kit_server()->n_families, 0);
}

static void t_the_last_system_is_served_and_the_next_is_not(ctest_t *test) {
    kit_shop();
    kit_table()->menu.tools[0].address.system = CALL_SYSTEM_MAX;
    CHECK(test, everything());
    CHECK(test, tool_is(2, 0, "lamp_light"));
    kit_table()->menu.tools[0].address.system = CALL_SYSTEM_MAX + 1u;
    CHECK(test, everything());
    CHECK_EQ_U64(test, kit_server()->n_toolsets, 2);
    kit_table()->menu.tools[0].address.system = 0;
    CHECK(test, everything());
    CHECK_EQ_U64(test, kit_server()->n_toolsets, 2);
}

static void t_a_tool_two_actions_name_is_left_out_with_both(ctest_t *test) {
    kit_shop();
    kit_add_action((kit_action){"doors", "peal", "bell_ring"});
    CHECK(test, served_kit_build(SYSTEM_TWO, SERVED_EVERY_ACTION));
    CHECK_EQ_U64(test, kit_server()->n_toolsets, 2);
    CHECK_EQ_U64(test, kit_server()->toolsets[0].n_tools, 1);
    CHECK(test, action_is(0, 0, "hang"));
    CHECK(test, action_is(1, 0, "open"));
    CHECK(test, !action_is(1, 1, "peal"));
}

static void t_rows_not_accepted_or_without_a_name_are_left_out(ctest_t *test) {
    kit_shop();
    kit_table()->menu.actions[0].accepted = 0;
    kit_table()->menu.actions[1].name.bytes = 0;
    kit_table()->menu.tools[3].accepted = 0;
    CHECK(test, everything());
    CHECK_EQ_U64(test, kit_server()->n_families, 1);
    CHECK_EQ_U64(test, kit_server()->n_toolsets, 1);
    CHECK(test, tool_is(0, 0, "bell_hang"));
    CHECK(test, action_is(0, 0, "hang"));
}

static void t_a_span_past_the_texts_leaves_an_empty_list(ctest_t *test) {
    kit_shop();
    kit_table()->menu.families[2].summary.start = kit_table()->texts.used;
    CHECK(test, !everything());
    CHECK_EQ_U64(test, kit_server()->n_toolsets + kit_server()->n_families, 0);
    kit_shop();
    kit_table()->texts.used = ENDPOINTS_TEXT_MAX + 1u;
    CHECK(test, !everything());
}

static void t_a_count_past_the_rows_leaves_an_empty_list(ctest_t *test) {
    kit_shop();
    kit_table()->menu.tool_count = ENDPOINTS_TOOLS_MAX + 1u;
    CHECK(test, !everything());
    CHECK_EQ_U64(test, kit_server()->n_toolsets, 0);
}

CTEST_SUITE("served_build", {"tools_are_sorted_by_address_and_row", t_tools_are_sorted_by_address_and_row},
            {"families_are_sorted_by_order_then_slot", t_families_are_sorted_by_order_then_slot},
            {"a_system_that_is_not_asked_for_is_left_out", t_a_system_that_is_not_asked_for_is_left_out},
            {"actions_past_the_count_are_left_out", t_actions_past_the_count_are_left_out},
            {"the_last_system_is_served_and_the_next_is_not", t_the_last_system_is_served_and_the_next_is_not},
            {"a_tool_two_actions_name_is_left_out_with_both", t_a_tool_two_actions_name_is_left_out_with_both},
            {"rows_not_accepted_or_without_a_name_are_left_out", t_rows_not_accepted_or_without_a_name_are_left_out},
            {"a_span_past_the_texts_leaves_an_empty_list", t_a_span_past_the_texts_leaves_an_empty_list},
            {"a_count_past_the_rows_leaves_an_empty_list", t_a_count_past_the_rows_leaves_an_empty_list})
