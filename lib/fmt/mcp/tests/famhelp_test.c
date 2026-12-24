#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcp/tests/famfx.h"

enum { LISTED_MAX = 2048, HELP_ARENA_STEP = 512, HELP_ARENA_FULL = 1 << 16 };

void fx_caps(size_t arena, size_t text, size_t body);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_bool_is(const json_value_t *root, const char *path, bool want);
const char *fx_join(const char *a, const char *b, const char *c);

static const char k_legacy[] = "2025-11-25";
static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_call_head[] =
    "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"things\",\"arguments\":";
static const char k_whole_tail[] =
    "\nGive action and that action's arguments; others are refused. Answers may name an action by its old tool name, "
    "shown in parentheses.\n"
    "- list (list_things): Lists things. Arguments: offset, kind.\n"
    "- add (add_thing): Adds a thing. Arguments: name (required), kind, count.\n"
    "- drop (drop_thing): Drops a thing. Arguments: offset, name (required).";
static const char k_names_tail[] =
    "\nGive action and that action's arguments; others are refused. Before an action you have not used yet, call help "
    "(reads only) with about=<action>: its rules and arguments, required ones marked. help alone gives one line for each "
    "action. Answers may name an action by its old tool name; help shows it.\n"
    "Actions: list, add, drop, help.";

static size_t summary_for(size_t described) { return described - strlen(k_whole_tail); }

static const mcp_server_t *long_server(void) { return famfx_padded(FAMFX_FINE, summary_for(LISTED_MAX + 1u)); }

static const json_value_t *listed(ctest_t *test, const mcp_server_t *server) {
    CHECK(test, fx_post(server, k_legacy, NULL, NULL, k_list));
    CHECK_EQ_I64(test, fx_status(), 200);
    return json_at(fx_at(fx_root(), "result>tools"), 0);
}

static void ends_with(ctest_t *test, const json_value_t *tool, const char *tail, size_t summary) {
    core_str_t text = {NULL, 0};
    CHECK(test, json_get_str(json_obj_get(tool, core_str_from_cstr("description")), &text));
    CHECK_EQ_U64(test, text.len, summary + strlen(tail));
    if (text.len == summary + strlen(tail)) CHECK_EQ_MEM(test, text.ptr + summary, strlen(tail), tail, strlen(tail));
}

static void t_a_text_that_fits_stays_as_it_is(ctest_t *test) {
    const json_value_t *tool = listed(test, famfx_padded(FAMFX_FINE, summary_for(LISTED_MAX)));
    ends_with(test, tool, k_whole_tail, summary_for(LISTED_MAX));
    CHECK_EQ_U64(test, json_len(fx_at(tool, "inputSchema>properties>action>enum")), 3);
    CHECK(test, fx_at(tool, "inputSchema>properties>about") == NULL);
}

static void t_a_longer_text_gives_the_names_and_help(ctest_t *test) {
    const json_value_t *tool = listed(test, long_server());
    ends_with(test, tool, k_names_tail, summary_for(LISTED_MAX + 1u));
    CHECK_EQ_U64(test, json_len(fx_at(tool, "inputSchema>properties>action>enum")), 4);
    CHECK(test, fx_str_is(tool, "inputSchema>properties>action>enum>3", "help"));
    CHECK(test, fx_str_is(tool, "inputSchema>properties>about>description",
                          "help (reads only): the action to explain. Without it help gives one line for each action."));
}

static void t_a_longer_text_whose_summary_does_not_name_help_stays_whole(ctest_t *test) {
    const mcp_server_t *server = famfx_padded_without_help(summary_for(LISTED_MAX + 1u));
    const json_value_t *tool = listed(test, server);
    ends_with(test, tool, k_whole_tail, summary_for(LISTED_MAX + 1u));
    CHECK_EQ_U64(test, json_len(fx_at(tool, "inputSchema>properties>action>enum")), 3);
    CHECK(test, fx_at(tool, "inputSchema>properties>about") == NULL);
}

static void t_a_family_with_a_help_or_an_about_of_its_own_keeps_its_text(ctest_t *test) {
    const json_value_t *tool = listed(test, famfx_padded(FAMFX_OWN_HELP, LISTED_MAX));
    CHECK_EQ_U64(test, json_len(fx_at(tool, "inputSchema>properties>action>enum")), 3);
    tool = listed(test, famfx_padded(FAMFX_OWN_ABOUT, LISTED_MAX));
    CHECK_EQ_U64(test, json_len(fx_at(tool, "inputSchema>properties>action>enum")), 3);
    CHECK(test, fx_at(tool, "inputSchema>properties>about>description") != NULL);
    CHECK(test, !fx_str_is(tool, "inputSchema>properties>about>description",
                           "help (reads only): the action to explain. Without it help gives one line for each action."));
}

static void answers(ctest_t *test, const mcp_server_t *server, const char *args, const char *text, bool is_error) {
    const unsigned before = famfx_tool_calls(0) + famfx_tool_calls(1);
    CHECK(test, fx_post(server, k_legacy, NULL, NULL, fx_join(k_call_head, args, "}}")));
    CHECK_EQ_I64(test, fx_status(), 200);
    CHECK(test, fx_str_is(fx_root(), "result>content>0>text", text));
    CHECK(test, fx_bool_is(fx_root(), "result>isError", is_error));
    CHECK_EQ_U64(test, famfx_admit_calls(), 0);
    CHECK_EQ_U64(test, famfx_tool_calls(0) + famfx_tool_calls(1), before);
}

static void t_help_alone_gives_one_line_for_each_action_and_runs_no_tool(ctest_t *test) {
    answers(test, long_server(), "{\"action\":\"help\"}",
            "One line for each action, with its old tool name in parentheses. help with about=<action> gives its rules and "
            "arguments.\n"
            "- list (list_things): Lists things.\n- add (add_thing): Adds a thing.\n- drop (drop_thing): Drops a thing.",
            false);
}

static void t_help_about_an_action_gives_its_line_its_arguments_and_its_rules(ctest_t *test) {
    answers(test, long_server(), "{\"action\":\"help\",\"about\":\"add\"}",
            "One action, with its old tool name in parentheses.\n"
            "- add (add_thing): Adds a thing. Arguments: name (required), kind, count.\n"
            "Adds one thing. A name that is there already is refused.",
            false);
}

static void t_an_unknown_about_names_the_actions_and_is_not_repeated(ctest_t *test) {
    static const char names[] = "about: give one of list, add, drop.";
    answers(test, long_server(), "{\"action\":\"help\",\"about\":\"nope\"}", names, true);
    answers(test, long_server(), "{\"action\":\"help\",\"about\":\"help\"}", names, true);
    answers(test, long_server(), "{\"action\":\"help\",\"about\":\"add_thing\"}", names, true);
    answers(test, long_server(), "{\"action\":\"help\",\"about\":7}", names, true);
    answers(test, long_server(), "{\"action\":\"help\",\"about\":\"add\",\"name\":\"x\"}", "help takes only about.", true);
}

static void t_only_a_family_with_help_names_it(ctest_t *test) {
    answers(test, long_server(), "{}", "action: required; give one of list, add, drop, help.", true);
    answers(test, long_server(), "{\"action\":\"nope\"}", "action: give one of list, add, drop, help.", true);
    answers(test, famfx_padded(FAMFX_FINE, 1), "{\"action\":\"help\"}", "action: give one of list, add, drop.", true);
}

static void t_an_action_of_a_family_with_help_runs_as_before(ctest_t *test) {
    CHECK(test, fx_post(long_server(), k_legacy, NULL, NULL, fx_join(k_call_head, "{\"action\":\"list\",\"offset\":3}", "}}")));
    CHECK(test, fx_str_is(fx_root(), "result>content>0>text", "first:{\"offset\":3}"));
    CHECK(test, fx_post(famfx_padded(FAMFX_OWN_HELP, LISTED_MAX), k_legacy, NULL, NULL,
                        fx_join(k_call_head, "{\"action\":\"help\",\"name\":\"y\"}", "}}")));
    CHECK(test, fx_str_is(fx_root(), "result>content>0>text", "first:{\"name\":\"y\"}"));
}

static void t_every_arena_size_gives_the_whole_answer_or_none(ctest_t *test) {
    const char *body = fx_join(k_call_head, "{\"action\":\"help\",\"about\":\"drop\"}", "}}");
    bool answered = false;
    for (size_t arena = HELP_ARENA_STEP; arena <= HELP_ARENA_FULL; arena += HELP_ARENA_STEP) {
        fx_caps(arena, SIZE_MAX, SIZE_MAX);
        CHECK(test, fx_post(long_server(), k_legacy, NULL, NULL, body));
        CHECK(test, fx_status() == 200 || (fx_status() == 500 && !answered));
        if (fx_status() != 200) continue;
        answered = true;
        CHECK(test, fx_bool_is(fx_root(), "result>isError", false));
        CHECK(test, fx_str_is(fx_root(), "result>content>0>text",
                              "One action, with its old tool name in parentheses.\n"
                              "- drop (drop_thing): Drops a thing. Arguments: offset, name (required).\n"));
    }
    fx_caps(SIZE_MAX, SIZE_MAX, SIZE_MAX);
    CHECK(test, answered);
}

CTEST_SUITE("mcp_family_help",
            {"a_text_that_fits_stays_as_it_is", t_a_text_that_fits_stays_as_it_is},
            {"a_longer_text_gives_the_names_and_help", t_a_longer_text_gives_the_names_and_help},
            {"a_longer_text_that_does_not_name_help_stays_whole", t_a_longer_text_whose_summary_does_not_name_help_stays_whole},
            {"a_family_with_its_own_help_or_about_keeps_its_text", t_a_family_with_a_help_or_an_about_of_its_own_keeps_its_text},
            {"help_alone_gives_one_line_for_each_action", t_help_alone_gives_one_line_for_each_action_and_runs_no_tool},
            {"help_about_an_action_gives_its_rules", t_help_about_an_action_gives_its_line_its_arguments_and_its_rules},
            {"an_unknown_about_names_the_actions", t_an_unknown_about_names_the_actions_and_is_not_repeated},
            {"only_a_family_with_help_names_it", t_only_a_family_with_help_names_it},
            {"an_action_of_a_family_with_help_runs_as_before", t_an_action_of_a_family_with_help_runs_as_before},
            {"every_arena_size_gives_the_whole_answer_or_none", t_every_arena_size_gives_the_whole_answer_or_none})
