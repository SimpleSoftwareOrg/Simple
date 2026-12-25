#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static void t_every_action_has_a_row(ctest_t *test) {
    acttable_fault fault;
    CHECK(test, acttable_ok(&access_ask_rights, &fault));
    CHECK_EQ_I64(test, fault.problem, ACTTABLE_FINE);
    CHECK_EQ_U64(test, access_ask_rights.count, 26);
    CHECK_EQ_U64(test, access_ask_table.tool_count, ACCESS_TOOL_COUNT);
    CHECK_EQ_I64(test, declare_table_check(&access_ask_table), DECLARE_FINE);
    CHECK(test, acttable_covers(&access_ask_rights, &access_ask_table) == NULL);
    for (uint32_t index = 0; index < ACCESS_TOOL_COUNT; index++) {
        CHECK_EQ_STR(test, access_ask_table.tools[index].name, access_ask_rights.rows[index].name);
    }
}

static void t_annotations_and_kept_flags_match(ctest_t *test) {
    const uint8_t both = DECLARE_READ_ONLY | DECLARE_DESTRUCTIVE;
    for (uint32_t index = 0; index < ACCESS_TOOL_COUNT; index++) {
        uint8_t notes = access_ask_table.tools[index].annotations;
        bool kept = access_ask_rights.rows[index].kept;
        bool answers_only = access_ask_rights.rows[index].event == ACCESS_KIND_WORK_ANSWERED;
        CHECK(test, (notes & both) != both);
        CHECK(test, kept == !answers_only);
    }
}

static void t_touch_rows_have_questions_and_agent_twins(ctest_t *test) {
    static const uint32_t touch_tools[] = {6, 7, 17, 18, 19};
    const char *suffix = "This only asks: nothing happens before an owner has touched a passkey for it.";
    for (uint32_t index = 0; index < 5u; index++) {
        const acttable_row *row = &access_ask_rights.rows[touch_tools[index]];
        const acttable_row *twin = &access_ask_rights.rows[ACCESS_TOOL_COUNT + index];
        const char *description = access_ask_table.tools[touch_tools[index]].description;
        size_t full_len = strlen(description);
        size_t suffix_len = strlen(suffix);
        CHECK_EQ_I64(test, row->level, ACTTABLE_TOUCH);
        CHECK_EQ_I64(test, row->question, ACTTABLE_KEY_RIGHT_MACHINE);
        CHECK_EQ_I64(test, twin->who, ACTTABLE_AGENT);
        CHECK_EQ_I64(test, twin->level, ACTTABLE_NORMAL);
        CHECK_EQ_I64(test, twin->question, ACTTABLE_NO_QUESTION);
        CHECK_EQ_U64(test, twin->act, 0);
        CHECK_EQ_U64(test, twin->event, row->event);
        CHECK(test, full_len >= suffix_len);
        CHECK(test, memcmp(description + full_len - suffix_len, suffix, suffix_len) == 0);
    }
}

static void t_module_layout_and_scratch(ctest_t *test) {
    CHECK_EQ_STR(test, access_ask_module.name, "work.access_ask");
    CHECK_EQ_U64(test, access_ask_module.read_count, 9);
    CHECK_EQ_U64(test, access_ask_module.state_bytes, 0);
    CHECK_EQ_U64(test, access_ask_module.scratch_bytes, 266240);
    CHECK_EQ_U64(test, sizeof(access_ask_scratch), 266240);
}

CTEST_SUITE("access_ask_table",
            {"every_action_has_a_row", t_every_action_has_a_row},
            {"annotations_and_kept_flags_match", t_annotations_and_kept_flags_match},
            {"touch_rows_have_questions_and_agent_twins", t_touch_rows_have_questions_and_agent_twins},
            {"module_layout_and_scratch", t_module_layout_and_scratch})
