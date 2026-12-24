#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/front/system/front_table.h"
#include "systems/posting/system/posting_system.h"
#include "tools/e2e/app/tests/newkit.h"

enum {
    CASE_ROOM = 16384,
    WANTED_ROOM = 8192,
    ARENA_ROOM = 8388608,
    LISTED_MAX = 2048,
    POSTING_TABLES = 3,
    POSTING_HELPED = 42,
    ALONE_STEPS = 6,
    CHANGE_STEP = 5,
    ANSWER_AT = 2
};

typedef struct helped_tool {
    const declare_action *action;
    const declare_tool *tool;
} helped_tool;

static const char k_alone_case[] =
    "case help\nat 1750000000\n"
    "call - posting.help {}\n"
    "call token:caller01 posting.help {}\n"
    "call token:expired posting.help {}\n"
    "call token:service_reader posting.help {}\n"
    "call token:caller01 people.add {\"name\":\"guest\",\"email\":\"caller02@example.org\"}\n"
    "call token:caller01 posting.help {}\n";

static char case_room[CASE_ROOM];
static char wanted[WANTED_ROOM];
static char kept[NEWKIT_LINE_BYTES];
static _Alignas(16) unsigned char arena_room[ARENA_ROOM];

static const declare_tool *posting_tool(const char *name) {
    static const declare_table *const tables[POSTING_TABLES] = {
        &posting_editorial_tools_table, &posting_channels_tools_table, &posting_assist_tools_table};
    for (uint32_t index = 0; index < POSTING_TABLES; index++) {
        for (uint16_t row = 0; row < tables[index]->tool_count; row++) {
            if (strcmp(tables[index]->tools[row].name, name) == 0) return &tables[index]->tools[row];
        }
    }
    return NULL;
}

static uint32_t posting_actions(helped_tool *helped, uint32_t room) {
    uint32_t count = 0;
    for (uint16_t row = 0; row < front_table.action_count; row++) {
        const declare_action *action = &front_table.actions[row];
        if (strcmp(action->family, "posting") != 0) continue;
        if (count < room) helped[count] = (helped_tool){action, posting_tool(action->tool)};
        count++;
    }
    return count;
}

static bool write_help_case(const helped_tool *helped) {
    int32_t used = snprintf(case_room, CASE_ROOM, "case help\nat 1750000000\n");
    for (uint32_t index = 0; index < POSTING_HELPED && used > 0 && used < CASE_ROOM; index++) {
        int32_t more = snprintf(case_room + used, (size_t)(CASE_ROOM - used), "call - posting.help {\"about\":\"%s\"}\n",
                                helped[index].action->name);
        if (more <= 0) return false;
        used += more;
    }
    return used > 0 && used < CASE_ROOM;
}

static const json_value_t *read_json(ctest_t *test, core_str_t text) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    CHECK(test, core_arena_init(&arena, arena_room, sizeof arena_room));
    CHECK_EQ_I64(test, json_parse(&arena, text, NULL, &root, NULL), JSON_OK);
    return root;
}

static void check_required(ctest_t *test, const char *schema, const char *line) {
    const json_value_t *required = json_obj_get(read_json(test, core_str_from_cstr(schema)), core_str_from_cstr("required"));
    for (size_t index = 0; required != NULL && index < json_len(required); index++) {
        core_str_t name = {NULL, 0};
        CHECK(test, json_get_str(json_at(required, index), &name));
        (void)snprintf(wanted, sizeof wanted, " %.*s (required)", (int32_t)name.len, name.ptr);
        CHECK(test, strstr(line, wanted) != NULL);
    }
}

static void check_helped(ctest_t *test, const helped_tool *helped, uint32_t step) {
    const char *line = newkit_line(step);
    int32_t length = snprintf(wanted, sizeof wanted,
                              "%u 0 One action, with its old tool name in parentheses.\\n- %s (%s): %s ", step,
                              helped->action->name, helped->action->tool, helped->action->summary);
    CHECK(test, length > 0 && length < WANTED_ROOM);
    CHECK(test, strncmp(line, wanted, strlen(wanted)) == 0);
    CHECK(test, helped->tool != NULL);
    if (helped->tool == NULL) return;
    (void)snprintf(wanted, sizeof wanted, "\\n%s", helped->tool->description);
    CHECK(test, strstr(line, wanted) != NULL);
    check_required(test, helped->tool->schema, line);
}

static void t_help_gives_every_posting_action_its_texts_and_arguments(ctest_t *test) {
    static helped_tool helped[POSTING_HELPED];
    CHECK_EQ_U64(test, posting_actions(helped, POSTING_HELPED), POSTING_HELPED);
    CHECK(test, write_help_case(helped));
    CHECK_EQ_I64(test, newkit_run(case_room), E2E_OK);
    for (uint32_t index = 0; index < POSTING_HELPED; index++) check_helped(test, &helped[index], index + 1u);
}

static void t_help_is_the_same_for_every_caller_and_after_a_change(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(k_alone_case), E2E_OK);
    CHECK(test, newkit_line_starts(1, "1 0 One line for each action"));
    CHECK(test, newkit_line_starts(CHANGE_STEP, "5 0 "));
    (void)snprintf(kept, sizeof kept, "%s", newkit_line(1));
    for (uint32_t step = 2; step <= ALONE_STEPS; step++) {
        if (step != CHANGE_STEP) CHECK_EQ_STR(test, newkit_line(step) + ANSWER_AT, kept + ANSWER_AT);
    }
}

static const json_value_t *listed_tools(ctest_t *test) {
    const json_value_t *root = NULL;
    CHECK_EQ_I64(test, newkit_run("case listed\nat 1750000000\ntools/list -\n"), E2E_OK);
    root = read_json(test, core_buf_str(&newkit_runner()->text));
    return json_obj_get(json_obj_get(root, core_str_from_cstr("result")), core_str_from_cstr("tools"));
}

static bool lists_help(const json_value_t *tool) {
    const json_value_t *place = json_obj_get(tool, core_str_from_cstr("inputSchema"));
    core_str_t last = {NULL, 0};
    place = json_obj_get(json_obj_get(place, core_str_from_cstr("properties")), core_str_from_cstr("action"));
    place = json_obj_get(place, core_str_from_cstr("enum"));
    return json_len(place) > 0 && json_get_str(json_at(place, json_len(place) - 1u), &last) &&
           core_str_eq(last, core_str_from_cstr("help"));
}

static bool awaits_issue_911(core_str_t name) {
    static const char *const longer[] = {"inbox", "cases"};
    for (size_t index = 0; index < sizeof longer / sizeof longer[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(longer[index]))) return true;
    }
    return false;
}

static void t_every_listed_text_fits_and_only_posting_has_help(ctest_t *test) {
    const json_value_t *tools = listed_tools(test);
    CHECK_EQ_U64(test, json_len(tools), front_table.family_count);
    for (size_t index = 0; index < json_len(tools); index++) {
        const json_value_t *tool = json_at(tools, index);
        core_str_t name = {NULL, 0};
        core_str_t text = {NULL, 0};
        CHECK(test, json_get_str(json_obj_get(tool, core_str_from_cstr("name")), &name));
        CHECK(test, json_get_str(json_obj_get(tool, core_str_from_cstr("description")), &text));
        CHECK(test, text.len <= LISTED_MAX || awaits_issue_911(name));
        CHECK_EQ_U64(test, lists_help(tool), core_str_eq(name, core_str_from_cstr("posting")));
    }
}

static void t_no_declared_action_is_called_help(ctest_t *test) {
    for (uint16_t row = 0; row < front_table.action_count; row++) {
        CHECK(test, strcmp(front_table.actions[row].name, "help") != 0);
    }
}

CTEST_SUITE("new_help",
            {"help_gives_every_posting_action_its_texts", t_help_gives_every_posting_action_its_texts_and_arguments},
            {"help_is_the_same_for_every_caller", t_help_is_the_same_for_every_caller_and_after_a_change},
            {"every_listed_text_fits_and_only_posting_has_help", t_every_listed_text_fits_and_only_posting_has_help},
            {"no_declared_action_is_called_help", t_no_declared_action_is_called_help})
