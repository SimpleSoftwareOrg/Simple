#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/declare/declare.h"
#include "systems/posting/editorial/editorial_tables/editorial_tables.h"

static void t_posting_tool_table_valid_and_ordered(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&posting_tool_table), DECLARE_FINE);
    CHECK_EQ_U64(test, posting_tool_table.tool_count, 9);
    CHECK_EQ_U64(test, posting_tool_table.family_count, 1);
    CHECK_EQ_U64(test, posting_tool_table.action_count, 9);
    CHECK_EQ_STR(test, posting_family_rows[0].name, "posting");
    CHECK_EQ_STR(test, posting_action_rows[0].name, "waiting");
    CHECK_EQ_STR(test, posting_action_rows[1].name, "show");
    CHECK_EQ_STR(test, posting_action_rows[2].name, "edit");
    CHECK_EQ_STR(test, posting_action_rows[2].summary,
                 "Create a new post revision from inline text or an uploaded text blob.");
    CHECK_EQ_STR(test, posting_action_rows[3].name, "approve");
    CHECK_EQ_STR(test, posting_action_rows[4].name, "approve_period");
    CHECK_EQ_STR(test, posting_action_rows[5].name, "reject");
    CHECK_EQ_STR(test, posting_action_rows[6].name, "withdraw");
    CHECK_EQ_STR(test, posting_action_rows[7].name, "schedule");
    CHECK_EQ_STR(test, posting_action_rows[8].name, "where");
    CHECK_EQ_STR(test, posting_tool_rows[0].name, "posting_waiting");
    CHECK_EQ_STR(test, posting_tool_rows[8].name, "posting_where");
    CHECK_EQ_U64(test, posting_tool_rows[0].annotations, 1);
    CHECK_EQ_U64(test, posting_tool_rows[1].annotations, 1);
    CHECK_EQ_U64(test, posting_tool_rows[6].annotations, 2);
    CHECK_EQ_U64(test, posting_tool_rows[8].annotations, 1);
}

CTEST_SUITE("editorial_posting",
            {"posting_tool_table_valid_and_ordered", t_posting_tool_table_valid_and_ordered})
