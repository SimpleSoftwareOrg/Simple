#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"
#include "systems/posting/system/posting_system.h"
#include "tools/e2e/app/golden_listed.h"
#include "tools/e2e/app/listed_case.h"
#include "tools/e2e/app/src/new_lines.h"
#include "tools/e2e/app/tests/newkit.h"

enum { BODY_AT = 4, LINES_BYTES = 1048576, SERVED_BYTES = 1024, POSTING_TABLES = 3, POSTING_TOOLS_IN_ALL = 42 };

static char lines_room[LINES_BYTES];
static char joined_room[LINES_BYTES];
static char served[SERVED_BYTES];

static void t_tools_list_and_initialize_equal_the_golden(ctest_t *test) {
    core_str_t golden = {(const char *)e2e_golden_listed, e2e_golden_listed_len};
    core_buf_t lines;
    core_buf_t joined;
    bool same;
    CHECK(test, core_buf_init(&lines, lines_room, sizeof lines_room));
    CHECK(test, core_buf_init(&joined, joined_room, sizeof joined_room));
    CHECK_EQ_I64(test, newkit_run((const char *)e2e_listed_case), E2E_OK);
    CHECK(test, new_lines_split(core_str_from_cstr(newkit_transcript()), &lines));
    CHECK(test, new_lines_join(golden, &joined));
    same = core_str_eq(core_buf_str(&lines), golden) &&
           core_str_eq(core_str_from_cstr(newkit_transcript()), core_buf_str(&joined));
    if (!same) fprintf(stderr, "tools/list or initialize moved: run tools/e2e/rerecord.sh listed and review the diff\n");
    CHECK(test, same);
}

static void t_a_signed_in_caller_is_listed_the_same_tools(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run("case listed\nat 1750000000\ntools/list -\ntools/list token:caller01\n"), E2E_OK);
    CHECK(test, newkit_line_holds(1, "\"tools\":[{\"name\":\"calendar\""));
    CHECK_EQ_STR(test, newkit_line(1) + BODY_AT, newkit_line(2) + BODY_AT);
}

static const declare_action *action_that_runs(const char *tool) {
    for (uint16_t row = 0; row < front_table.action_count; row++) {
        if (strcmp(front_table.actions[row].tool, tool) == 0) return &front_table.actions[row];
    }
    return NULL;
}

static uint32_t served_times(const char *wanted) {
    uint32_t times = 0;
    const char *found = strstr(newkit_transcript(), wanted);
    while (found != NULL) {
        times++;
        found = strstr(found + 1, wanted);
    }
    return times;
}

static void check_tool_is_served(ctest_t *test, const declare_tool *tool) {
    const declare_action *action = action_that_runs(tool->name);
    int32_t length;
    CHECK(test, action != NULL);
    if (action == NULL) return;
    CHECK_EQ_STR(test, action->family, "posting");
    length = snprintf(served, SERVED_BYTES, "\\n- %s (%s): %s", action->name, tool->name, action->summary);
    CHECK(test, length > 0 && length < SERVED_BYTES);
    CHECK_EQ_U64(test, served_times(served), 1);
    CHECK_EQ_U64(test, served_times(action->summary), 1);
}

static void check_names_are_listed(ctest_t *test) {
    core_buf_t names;
    CHECK(test, core_buf_init(&names, joined_room, sizeof joined_room));
    core_buf_put_str(&names, core_str_from_cstr("\\\\u000aActions: "));
    for (uint16_t row = 0; row < front_table.action_count; row++) {
        if (strcmp(front_table.actions[row].family, "posting") != 0) continue;
        core_buf_put_str(&names, core_str_from_cstr(front_table.actions[row].name));
        core_buf_put_str(&names, core_str_from_cstr(", "));
    }
    core_buf_put_str(&names, core_str_from_cstr("help.\""));
    CHECK_EQ_U64(test, served_times(core_buf_str(&names).ptr), 1);
}

static void t_every_posting_tool_is_served_with_the_summary_of_its_front_row(ctest_t *test) {
    static const declare_table *const tables[POSTING_TABLES] = {
        &posting_editorial_tools_table, &posting_channels_tools_table, &posting_assist_tools_table};
    uint32_t tools = 0;
    CHECK_EQ_I64(test, newkit_run("case listed\nat 1750000000\ntools/list -\n"), E2E_OK);
    check_names_are_listed(test);
    CHECK_EQ_I64(test, newkit_run("case help\nat 1750000000\ncall - posting.help {}\n"), E2E_OK);
    for (uint32_t index = 0; index < POSTING_TABLES; index++) {
        for (uint16_t row = 0; row < tables[index]->tool_count; row++) {
            check_tool_is_served(test, &tables[index]->tools[row]);
            tools++;
        }
    }
    CHECK_EQ_U64(test, tools, POSTING_TOOLS_IN_ALL);
}

CTEST_SUITE("new_golden",
            {"tools_list_and_initialize_equal_the_golden", t_tools_list_and_initialize_equal_the_golden},
            {"a_signed_in_caller_is_listed_the_same_tools", t_a_signed_in_caller_is_listed_the_same_tools},
            {"every_posting_tool_is_served_with_the_summary_of_its_front_row",
             t_every_posting_tool_is_served_with_the_summary_of_its_front_row})
