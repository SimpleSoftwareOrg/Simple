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

static void check_service_tools(ctest_t *test, const char *const *listed, const char *const *wanted, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, listed[index], wanted[index]);
        CHECK_EQ_U64(test, actions_naming(wanted[index]), 1);
    }
}

static void t_the_reader_may_call_only_its_three_tools(ctest_t *test) {
    static const char *const wanted[] = {"submit_invoice_file", "list_invoice_files_to_read", "submit_invoice_reading"};
    CHECK_EQ_U64(test, front_server.service_tool_count, 3);
    if (front_server.service_tool_count == 3) check_service_tools(test, front_server.service_tools, wanted, 3);
}

static void t_the_desk_and_inbox_workers_keep_only_their_tools(ctest_t *test) {
    static const char *const desk[] = {"posting_desk_claim", "posting_desk_report", "posting_desk_renew",
                                       "posting_desk_blob"};
    static const char *const inbox[] = {"inbox_submit", "inbox_known"};
    CHECK_EQ_U64(test, front_server.desk_tool_count, 4);
    CHECK_EQ_U64(test, front_server.inbox_tool_count, 2);
    if (front_server.desk_tool_count == 4) check_service_tools(test, front_server.desk_tools, desk, 4);
    if (front_server.inbox_tool_count == 2) check_service_tools(test, front_server.inbox_tools, inbox, 2);
}

static bool listed_in(const char *tool, const char *const *list, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (strcmp(list[index], tool) == 0) return true;
    }
    return false;
}

static bool action_is_cases(const char *tool) {
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        if (strcmp(front_actions[index].tool, tool) == 0) return strcmp(front_actions[index].family, "cases") == 0;
    }
    return false;
}

static void t_the_audited_refusal_list_holds_only_the_cases_tools(ctest_t *test) {
    uint32_t cases_actions = 0;
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        if (strcmp(front_actions[index].family, "cases") != 0) continue;
        cases_actions++;
        CHECK(test, listed_in(front_actions[index].tool, front_server.audited_refusal_tools,
                              front_server.audited_refusal_tool_count));
    }
    CHECK_EQ_U64(test, front_server.audited_refusal_tool_count, cases_actions);
    for (uint8_t index = 0; index < front_server.audited_refusal_tool_count; index++) {
        const char *tool = front_server.audited_refusal_tools[index];
        CHECK_EQ_U64(test, actions_naming(tool), 1);
        CHECK(test, action_is_cases(tool));
        CHECK(test, declare_service_system_refuses(&front_table, core_str_from_cstr(tool)));
        CHECK(test, !declare_service_may_as(&front_table, CALL_CALLER_READER, core_str_from_cstr(tool)));
        CHECK(test, !declare_service_may_as(&front_table, CALL_CALLER_DESK, core_str_from_cstr(tool)));
        CHECK(test, !declare_service_may_as(&front_table, CALL_CALLER_INBOX, core_str_from_cstr(tool)));
    }
}

static void check_front_action_services(ctest_t *test, const char *tool) {
    core_str_t name = core_str_from_cstr(tool);
    bool reader = listed_in(tool, front_server.service_tools, front_server.service_tool_count);
    bool desk = listed_in(tool, front_server.desk_tools, front_server.desk_tool_count);
    bool inbox = listed_in(tool, front_server.inbox_tools, front_server.inbox_tool_count);
    bool audited = listed_in(tool, front_server.audited_refusal_tools, front_server.audited_refusal_tool_count);
    CHECK_EQ_I64(test, declare_service_may_as(&front_table, CALL_CALLER_READER, name), reader);
    CHECK_EQ_I64(test, declare_service_may_as(&front_table, CALL_CALLER_DESK, name), desk);
    CHECK_EQ_I64(test, declare_service_may_as(&front_table, CALL_CALLER_INBOX, name), inbox);
    CHECK_EQ_I64(test, declare_service_system_refuses(&front_table, name), audited);
    CHECK(test, (uint32_t)reader + (uint32_t)desk + (uint32_t)inbox + (uint32_t)audited <= 1u);
}

static void check_list_entry(ctest_t *test, const char *const *list, uint8_t index) {
    const char *tool = list[index];
    CHECK(test, tool != NULL && tool[0] != '\0');
    if (tool == NULL || tool[0] == '\0') return;
    CHECK_EQ_U64(test, actions_naming(tool), 1);
    for (uint8_t prev = 0; prev < index; prev++) {
        CHECK(test, list[prev] == NULL || strcmp(list[prev], tool) != 0);
    }
}

static void check_list_existing_unique(ctest_t *test, const char *const *list, uint8_t count) {
    CHECK(test, count == 0u || list != NULL);
    for (uint8_t index = 0; index < count && list != NULL; index++) check_list_entry(test, list, index);
}

static void t_the_service_tables_name_existing_unique_tools(ctest_t *test) {
    check_list_existing_unique(test, front_server.service_tools, front_server.service_tool_count);
    check_list_existing_unique(test, front_server.desk_tools, front_server.desk_tool_count);
    check_list_existing_unique(test, front_server.inbox_tools, front_server.inbox_tool_count);
    check_list_existing_unique(test, front_server.audited_refusal_tools, front_server.audited_refusal_tool_count);
}

static void t_every_other_front_action_refuses_every_service(ctest_t *test) {
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        check_front_action_services(test, front_actions[index].tool);
    }
    for (uint16_t index = 0; index < front_table.tool_count; index++) {
        check_front_action_services(test, front_tools[index].name);
    }
}

CTEST_SUITE("front_initial",
            {"the_initial_table_equals_front_table", t_the_initial_table_equals_front_table},
            {"the_initial_table_names_the_exported_arrays", t_the_initial_table_names_the_exported_arrays},
            {"the_server_row_reserves_the_reader_email", t_the_server_row_reserves_the_reader_email},
            {"the_reader_may_call_only_its_three_tools", t_the_reader_may_call_only_its_three_tools},
            {"the_desk_and_inbox_workers_keep_only_their_tools",
             t_the_desk_and_inbox_workers_keep_only_their_tools},
            {"the_audited_refusal_list_holds_only_the_cases_tools",
             t_the_audited_refusal_list_holds_only_the_cases_tools},
            {"the_service_tables_name_existing_unique_tools",
             t_the_service_tables_name_existing_unique_tools},
            {"every_other_front_action_refuses_every_service",
             t_every_other_front_action_refuses_every_service})
