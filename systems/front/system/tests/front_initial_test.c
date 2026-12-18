#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

enum { WIRE_ROOM = 32768, DECLARE_INSTANCE = 5 };

static const declare_state *initial_state(void) {
    return front_system.subsystems[0].instances[DECLARE_INSTANCE].initial;
}

static void t_the_initial_table_equals_front_table(ctest_t *test) {
    const declare_state *state = initial_state();
    const declare_table *initial = state == NULL ? NULL : &state->table;
    CHECK(test, initial != NULL);
    if (initial == NULL) return;
    CHECK(test, initial->families == front_table.families);
    CHECK(test, initial->actions == front_table.actions);
    CHECK(test, initial->server == front_table.server);
    CHECK(test, initial->endpoints == front_table.endpoints);
    CHECK(test, initial->tools == front_table.tools);
    CHECK_EQ_U64(test, initial->tool_count, front_table.tool_count);
    CHECK_EQ_U64(test, initial->family_count, front_table.family_count);
    CHECK_EQ_U64(test, initial->action_count, front_table.action_count);
    CHECK_EQ_U64(test, initial->endpoint_count, front_table.endpoint_count);
}

static void t_the_initial_table_names_the_exported_arrays(ctest_t *test) {
    CHECK_EQ_STR(test, front_system.subsystems[0].instances[DECLARE_INSTANCE].module->name, "declare.rows");
    CHECK_EQ_U64(test, front_table.family_count, FRONT_FAMILIES);
    CHECK_EQ_U64(test, front_table.action_count, FRONT_ACTIONS);
    CHECK_EQ_U64(test, front_table.endpoint_count, FRONT_ENDPOINTS);
    CHECK(test, front_table.families == front_families);
    CHECK(test, front_table.actions == front_actions);
    CHECK(test, front_table.endpoints == front_endpoints);
    CHECK(test, front_table.server == &front_server);
}

static void t_the_server_row_reserves_the_reader_email(ctest_t *test) {
    static unsigned char wire[WIRE_ROOM];
    declare_ref ref = {.row_kind = DECLARE_SERVER, .row = 0};
    declare_view view;
    uint32_t bytes = declare_wire_write(&front_table, ref, wire, sizeof wire);
    CHECK_EQ_STR(test, front_server.service_email, "invoice-reader@service.invalid");
    CHECK(test, front_server.service_name == NULL);
    CHECK(test, bytes > 0u);
    CHECK(test, declare_wire_read(wire, bytes, DECLARE_SERVER, &view));
    CHECK_EQ_U64(test, view.texts[3].len, strlen(front_server.service_email));
    CHECK_EQ_MEM(test, view.texts[3].ptr, view.texts[3].len, front_server.service_email, view.texts[3].len);
    CHECK_EQ_U64(test, declare_table_check(&front_table), DECLARE_FINE);
}

static uint32_t actions_naming(const char *tool) {
    uint32_t count = 0;
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        if (strcmp(front_actions[index].tool, tool) == 0) count++;
    }
    return count;
}

static void t_the_reader_may_call_only_its_three_tools(ctest_t *test) {
    static const char *const wanted[] = {"submit_invoice_file", "list_invoice_files_to_read", "submit_invoice_reading"};
    CHECK_EQ_U64(test, front_server.service_tool_count, sizeof wanted / sizeof wanted[0]);
    if (front_server.service_tool_count != sizeof wanted / sizeof wanted[0]) return;
    for (uint8_t index = 0; index < front_server.service_tool_count; index++) {
        CHECK_EQ_STR(test, front_server.service_tools[index], wanted[index]);
        CHECK_EQ_U64(test, actions_naming(wanted[index]), 1);
    }
}

CTEST_SUITE("front_initial",
            {"the_initial_table_equals_front_table", t_the_initial_table_equals_front_table},
            {"the_initial_table_names_the_exported_arrays", t_the_initial_table_names_the_exported_arrays},
            {"the_server_row_reserves_the_reader_email", t_the_server_row_reserves_the_reader_email},
            {"the_reader_may_call_only_its_three_tools", t_the_reader_may_call_only_its_three_tools})
