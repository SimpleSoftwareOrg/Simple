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

static void posting_tool_rows_put_digest(const uint8_t *digest, char *line) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t place = 0; place < DECLARE_HASH_BYTES; place++) {
        line[4u * place] = '\\';
        line[4u * place + 1u] = 'x';
        line[4u * place + 2u] = digits[digest[place] >> 4];
        line[4u * place + 3u] = digits[digest[place] & 15u];
    }
    line[4u * DECLARE_HASH_BYTES] = '\0';
}

static void posting_tool_rows_check_digests(ctest_t *test, const declare_table *table) {
    static unsigned char wire[DECLARE_WIRE_MAX];
    for (uint16_t row = 0; row < table->tool_count; row++) {
        const declare_ref ref = {.row_kind = DECLARE_TOOL, .reserved = 0, .row = row};
        uint8_t hash[DECLARE_HASH_BYTES];
        char written[4 * DECLARE_HASH_BYTES + 1];
        char wanted[4 * DECLARE_HASH_BYTES + 1];
        const uint32_t bytes = declare_wire_write(table, ref, wire, sizeof wire);
        CHECK(test, bytes > 0u && table->tools[row].digest != NULL);
        if (bytes == 0u || table->tools[row].digest == NULL) continue;
        declare_wire_hash(wire, bytes, hash);
        posting_tool_rows_put_digest((const uint8_t *)table->tools[row].digest, written);
        posting_tool_rows_put_digest(hash, wanted);
        CHECK_EQ_STR(test, written, wanted);
    }
}

static void t_every_posting_tool_row_names_the_digest_of_its_text(ctest_t *test) {
    posting_tool_rows_check_digests(test, &posting_editorial_tools_table);
    posting_tool_rows_check_digests(test, &posting_channels_tools_table);
    posting_tool_rows_check_digests(test, &posting_assist_tools_table);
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
            {"every_row_names_the_digest_of_its_text", t_every_posting_tool_row_names_the_digest_of_its_text},
            {"leave_every_summary_to_front", t_posting_tool_rows_leave_every_summary_to_front})
