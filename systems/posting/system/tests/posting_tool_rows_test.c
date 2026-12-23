#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_rows_kit.h"

enum { POSTING_DECLARING_INSTANCES = 3 };

static void t_posting_tool_rows_are_valid_and_ordered(ctest_t *test) {
    static const char *const names[9] = {
        "posting_waiting", "posting_show", "posting_edit", "posting_approve", "posting_approve_period",
        "posting_reject", "posting_withdraw", "posting_schedule", "posting_where"};
    static const uint8_t annotations[9] = {1, 1, 0, 0, 0, 0, 2, 0, 1};
    CHECK_EQ_I64(test, declare_table_check(&posting_editorial_tools_table), DECLARE_FINE);
    CHECK_EQ_U64(test, posting_editorial_tools_table.tool_count, 24);
    for (uint16_t row = 0; row < 9u; row++) {
        CHECK_EQ_STR(test, posting_editorial_tools_table.tools[row].name, names[row]);
        CHECK_EQ_U64(test, posting_editorial_tools_table.tools[row].annotations, annotations[row]);
    }
}

static void t_posting_tool_rows_of_the_desk_are_valid_and_ordered(ctest_t *test) {
    static const char *const names[3] = {"posting_desk_claim", "posting_desk_report", "posting_desk_renew"};
    CHECK_EQ_I64(test, declare_table_check(&posting_assist_tools_table), DECLARE_FINE);
    CHECK_EQ_I64(test, declare_table_check(&posting_channels_tools_table), DECLARE_FINE);
    for (uint16_t row = 0; row < 3u; row++) {
        CHECK_EQ_STR(test, posting_assist_tools_table.tools[row].name, names[row]);
        CHECK_EQ_U64(test, posting_assist_tools_table.tools[row].annotations, 0);
    }
}

static void t_posting_tool_rows_fit_one_application(ctest_t *test) {
    CHECK_EQ_I64(test, posting_rows_kit_check(), DECLARE_FINE);
}

static uint32_t posting_tool_rows_check_part(ctest_t *test, const ev_subsystem *part) {
    uint32_t declaring = 0;
    for (uint16_t slot = 0; slot < part->instance_count; slot++) {
        const declare_state *rows = part->instances[slot].initial;
        if (part->instances[slot].module != &declare_module) continue;
        declaring++;
        CHECK(test, rows != NULL);
        if (rows == NULL) continue;
        CHECK(test, rows->table.actions == NULL && rows->table.families == NULL);
        CHECK_EQ_U64(test, rows->table.action_count, 0);
        CHECK_EQ_U64(test, rows->table.family_count, 0);
    }
    return declaring;
}

static void t_posting_tool_rows_leave_every_summary_to_front(ctest_t *test) {
    uint32_t declaring = 0;
    for (uint16_t part = 0; part < posting_system.subsystem_count; part++) {
        declaring += posting_tool_rows_check_part(test, &posting_system.subsystems[part]);
    }
    CHECK_EQ_U64(test, declaring, POSTING_DECLARING_INSTANCES);
}

CTEST_SUITE("posting_tool_rows",
            {"are_valid_and_ordered", t_posting_tool_rows_are_valid_and_ordered},
            {"of_the_desk_are_valid_and_ordered", t_posting_tool_rows_of_the_desk_are_valid_and_ordered},
            {"fit_one_application", t_posting_tool_rows_fit_one_application},
            {"leave_every_summary_to_front", t_posting_tool_rows_leave_every_summary_to_front})
