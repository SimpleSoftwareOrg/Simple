#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/acttable/tests/acttable_kit.h"

static const char *missing(const declare_tool *tools, uint16_t tool_count, const declare_action *actions, uint16_t action_count) {
    const declare_table declared = {.tools = tools, .actions = actions, .tool_count = tool_count, .action_count = action_count};
    return acttable_covers(&acttable_kit_table, &declared);
}

static void a_declared_tool_without_a_row_is_named(ctest_t *test) {
    static const declare_tool tools[] = {{.name = "look"}, {.name = "send_back"}, {.name = "paint"}, {.name = "sing"}};
    CHECK(test, missing(tools, 2, NULL, 0) == NULL);
    CHECK_EQ_STR(test, missing(tools, 3, NULL, 0), "paint");
    CHECK_EQ_STR(test, missing(tools, 4, NULL, 0), "paint");
}

static void a_declared_action_without_a_row_is_named(ctest_t *test) {
    static const declare_tool tools[] = {{.name = "look"}};
    static const declare_action actions[] = {
        {.family = "release", .name = "back", .tool = "send_back"},
        {.family = "release", .name = "public_text"},
        {.family = "release", .name = "look", .tool = "paint"},
    };
    static const declare_action alone[] = {{.family = "release", .name = "sing", .tool = ""}};
    CHECK(test, missing(tools, 1, actions, 2) == NULL);
    CHECK_EQ_STR(test, missing(tools, 1, actions, 3), "paint");
    CHECK_EQ_STR(test, missing(tools, 1, alone, 1), "sing");
}

static void what_is_retired_needs_no_row(ctest_t *test) {
    static const declare_tool tools[] = {{.name = ""}, {.name = NULL}, {.name = "paint"}};
    static const declare_action actions[] = {{.family = "release", .name = "", .tool = "paint"}, {.name = "sing"}};
    CHECK(test, missing(tools, 2, actions, 1) == NULL);
    CHECK_EQ_STR(test, missing(tools, 3, NULL, 0), "paint");
    CHECK_EQ_STR(test, missing(tools, 2, actions, 2), "sing");
}

static void an_empty_table_covers_nothing(ctest_t *test) {
    static const declare_tool tools[] = {{.name = "look"}};
    const declare_table declared = {.tools = tools, .tool_count = 1};
    CHECK_EQ_STR(test, acttable_covers(&(acttable){0}, &declared), "look");
    CHECK(test, acttable_covers(&(acttable){0}, &(declare_table){0}) == NULL);
}

CTEST_SUITE("acttable_covers", {"a_declared_tool_without_a_row_is_named", a_declared_tool_without_a_row_is_named},
            {"a_declared_action_without_a_row_is_named", a_declared_action_without_a_row_is_named},
            {"what_is_retired_needs_no_row", what_is_retired_needs_no_row},
            {"an_empty_table_covers_nothing", an_empty_table_covers_nothing})
