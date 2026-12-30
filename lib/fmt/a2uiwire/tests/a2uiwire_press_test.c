#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/a2uiwire/press_client_fixture.h"
#include "lib/fmt/a2uiwire/press_server_fixture.h"

#define PRESS_NAME "\"org_simplesoftware_jui_press\":"
#define PRESS_WHOLE "\"0123456789abcdef-7\""
#define PRESS_COUNT(table) (sizeof(table) / sizeof(table)[0])

enum { PRESS_LINE_ROOM = 1024, PRESS_EXAMPLES = 5, PRESS_ANSWER_MAX = 72 };

static a2ui_scratch_t scratch;
static a2ui_in_event_t event;
static char line_room[PRESS_LINE_ROOM];
static char answer_room[PRESS_LINE_ROOM];

static core_str_t action_line(const char *before, const char *value, const char *after) {
    core_buf_t line;
    (void)core_buf_init(&line, line_room, sizeof line_room);
    core_buf_put_str(&line, core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\"go\",\"surfaceId\":\"s\","
                                               "\"sourceComponentId\":\"root\",\"timestamp\":\"t\",\"metadata\":"));
    core_buf_put_str(&line, core_str_from_cstr(before));
    core_buf_put_str(&line, core_str_from_cstr(value));
    core_buf_put_str(&line, core_str_from_cstr(after));
    core_buf_put_str(&line, core_str_from_cstr("}}\n"));
    return core_buf_str(&line);
}

static void check_action_without_number(ctest_t *test, core_str_t line) {
    a2ui_press_t press = {9, 9};
    CHECK(test, a2ui_decode_line(&scratch, line, &event));
    CHECK_EQ_I64(test, event.kind, A2UI_IN_ACTION);
    CHECK_EQ_I64(test, event.reason, A2UI_REASON_NONE);
    CHECK_EQ_STR(test, event.action.name, "go");
    CHECK_EQ_STR(test, event.action.source_component_id, "root");
    CHECK(test, event.action.has_metadata);
    CHECK(test, !a2ui_press_of(&event, &press));
    CHECK_EQ_U64(test, press.session, 0);
    CHECK_EQ_U64(test, press.input, 0);
}

static void check_number(ctest_t *test, core_str_t line, a2ui_press_t expected) {
    a2ui_press_t press = {9, 9};
    CHECK(test, a2ui_decode_line(&scratch, line, &event));
    CHECK(test, a2ui_press_of(&event, &press));
    CHECK_EQ_U64(test, press.session, expected.session);
    CHECK_EQ_U64(test, press.input, expected.input);
}

static void test_the_number_is_read(ctest_t *test) {
    static const struct {
        const char *value;
        a2ui_press_t press;
    } rows[] = {
        {"\"0123456789abcdef-7\"", {0x0123456789abcdefu, 7}},
        {"\"fedcba9876543210-10\"", {0xfedcba9876543210u, 10}},
        {"\"0000000000000000-0\"", {0, 0}},
        {"\"ffffffffffffffff-4294967295\"", {UINT64_MAX, UINT32_MAX}},
        {"\"0123456789abcdef\\u002d7\"", {0x0123456789abcdefu, 7}},
    };
    for (size_t row = 0; row < PRESS_COUNT(rows); row++) {
        check_number(test, action_line("{\"extensions\":{" PRESS_NAME, rows[row].value, "}}"), rows[row].press);
    }
}

static void test_the_number_is_found_among_others(ctest_t *test) {
    const a2ui_press_t press = {0x0123456789abcdefu, 7};
    check_number(test, action_line("{\"extensions\":{\"first\":{\"deep\":[1]}," PRESS_NAME, PRESS_WHOLE, ",\"last\":\"x\"}}"), press);
    check_number(test, action_line("{\"other\":{" PRESS_NAME "1},\"extensions\":{" PRESS_NAME, PRESS_WHOLE, "}}"), press);
    check_number(test, action_line("{\"extensions\":{\"deep\":{" PRESS_NAME "1}," PRESS_NAME, PRESS_WHOLE, "}}"), press);
    check_number(test, action_line("{\"extensions\":{" PRESS_NAME, PRESS_WHOLE, "},\"later\":{" PRESS_NAME "1}}"), press);
}

static void test_a_wrong_number_never_loses_the_action(ctest_t *test) {
    static const char *const values[] = {
        "\"\"",
        "\"0123456789abcdef\"",
        "\"0123456789abcdef-\"",
        "\"-7\"",
        "\"0123456789abcde-7\"",
        "\"0123456789abcdef0-7\"",
        "\"0123456789ABCDEF-7\"",
        "\"0123456789abcdeg-7\"",
        "\"0123456789abcdef_7\"",
        "\"0123456789abcdef--7\"",
        "\"0123456789abcdef-07\"",
        "\"0123456789abcdef-4294967296\"",
        "\"0123456789abcdef-18446744073709551623\"",
        "\"0123456789abcdef-7 \"",
        "\" 0123456789abcdef-7\"",
        "\"0123456789abcdef-7\\u0000\"",
        "7",
        "null",
        "[\"0123456789abcdef-7\"]",
        "{\"press\":\"0123456789abcdef-7\"}",
    };
    CHECK_EQ_U64(test, PRESS_COUNT(values), 20);
    for (size_t row = 0; row < PRESS_COUNT(values); row++) {
        check_action_without_number(test, action_line("{\"extensions\":{" PRESS_NAME, values[row], "}}"));
    }
}

static void test_a_number_in_another_place_is_no_number(ctest_t *test) {
    static const char *const places[][2] = {
        {"", ""},
        {"{" PRESS_NAME, "}"},
        {"{\"extensions\":", "}"},
        {"{\"extensions\":[", "]}"},
        {"[{\"extensions\":{" PRESS_NAME, "}}]"},
        {"{\"extension\":{" PRESS_NAME, "}}"},
        {"{\"deep\":{\"extensions\":{" PRESS_NAME, "}}}"},
        {"{\"extensions\":{\"deep\":{" PRESS_NAME, "}}}"},
        {"{\"extensions\":{\"org_simplesoftware_jui_digest\":", "}}"},
        {"{\"extensions\":{},\"later\":{" PRESS_NAME, "}}"},
    };
    for (size_t row = 0; row < PRESS_COUNT(places); row++) {
        check_action_without_number(test, action_line(places[row][0], PRESS_WHOLE, places[row][1]));
    }
}

static void test_two_numbers_are_no_number(ctest_t *test) {
    static const char *const places[][2] = {
        {"{\"extensions\":{" PRESS_NAME, "," PRESS_NAME PRESS_WHOLE "}}"},
        {"{\"extensions\":{" PRESS_NAME "1," PRESS_NAME, "}}"},
        {"{\"extensions\":{" PRESS_NAME, "},\"extensions\":{}}"},
        {"{\"extensions\":1,\"extensions\":{" PRESS_NAME, "}}"},
    };
    for (size_t row = 0; row < PRESS_COUNT(places); row++) {
        check_action_without_number(test, action_line(places[row][0], PRESS_WHOLE, places[row][1]));
    }
}

static void test_an_event_without_a_number_has_none(ctest_t *test) {
    a2ui_press_t press = {9, 9};
    check_number(test, action_line("{\"extensions\":{" PRESS_NAME, PRESS_WHOLE, "}}"), (a2ui_press_t){0x0123456789abcdefu, 7});
    CHECK(test, !a2ui_press_of(&event, NULL));
    CHECK(test, !a2ui_press_of(NULL, &press));
    CHECK_EQ_U64(test, press.session, 0);
    core_str_t plain = core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\"go\",\"surfaceId\":\"s\","
                                          "\"sourceComponentId\":\"root\",\"timestamp\":\"t\"}}\n");
    CHECK(test, a2ui_decode_line(&scratch, plain, &event));
    CHECK(test, !a2ui_press_of(&event, &press));
    core_str_t wrapped = core_str_from_cstr("{\"message\":{\"version\":\"1.0\",\"action\":{\"metadata\":{\"extensions\":{" PRESS_NAME PRESS_WHOLE
                                            "}}}},\"metadata\":{\"a2uiRendererDataModel\":{}}}\n");
    CHECK(test, a2ui_decode_line(&scratch, wrapped, &event));
    CHECK(test, !a2ui_press_of(&event, &press));
}

static core_str_t next_line(core_str_t *rest) {
    core_str_t line;
    (void)core_str_split_once(*rest, core_str_from_cstr("\n"), &line, rest);
    line.len++;
    return line;
}

static void test_the_shared_examples_read_and_write_back_equal(ctest_t *test) {
    core_str_t client = {(const char *)press_client_fixture, press_client_fixture_len};
    core_str_t server = {(const char *)press_server_fixture, press_server_fixture_len};
    core_buf_t out;
    size_t count = 0;
    CHECK(test, core_buf_init(&out, answer_room, sizeof answer_room));
    for (; client.len > 0 && server.len > 0; count++) {
        a2ui_press_t answered = {9, 9};
        CHECK(test, a2ui_answered_of(next_line(&server), &answered));
        check_number(test, next_line(&client), answered);
        CHECK_EQ_I64(test, a2ui_encode_answered(&out, &answered), A2UI_OUT_OK);
    }
    CHECK_EQ_U64(test, count, PRESS_EXAMPLES);
    CHECK_EQ_U64(test, client.len + server.len, 0);
    CHECK_EQ_MEM(test, answer_room, core_buf_len(&out), press_server_fixture, press_server_fixture_len);
}

static void test_the_answer_is_one_fixed_line(ctest_t *test) {
    static const char expected[] = "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-4294967295\"}}\n";
    const a2ui_press_t press = {0x0123456789abcdefu, UINT32_MAX};
    a2ui_press_t again = {9, 9};
    core_buf_t out;
    CHECK(test, core_buf_init(&out, answer_room, sizeof answer_room));
    CHECK_EQ_I64(test, a2ui_encode_answered(&out, &press), A2UI_OUT_OK);
    CHECK_EQ_MEM(test, answer_room, core_buf_len(&out), expected, sizeof expected - 1u);
    CHECK_EQ_U64(test, core_buf_len(&out), PRESS_ANSWER_MAX);
    CHECK(test, a2ui_answered_of((core_str_t){expected, sizeof expected - 2u}, &again));
    CHECK_EQ_U64(test, again.session, press.session);
    CHECK_EQ_U64(test, again.input, press.input);
}

static void test_too_little_room_writes_nothing(ctest_t *test) {
    const a2ui_press_t press = {0x0123456789abcdefu, UINT32_MAX};
    core_buf_t out;
    CHECK(test, core_buf_init(&out, answer_room, PRESS_ANSWER_MAX));
    core_buf_put_char(&out, 'x');
    CHECK_EQ_I64(test, a2ui_encode_answered(&out, &press), A2UI_OUT_OVERFLOW);
    CHECK_EQ_MEM(test, answer_room, core_buf_len(&out), "x", 1);
    CHECK_EQ_I64(test, a2ui_encode_answered(NULL, &press), A2UI_OUT_BAD_ARG);
    CHECK(test, core_buf_init(&out, answer_room, sizeof answer_room));
    CHECK_EQ_I64(test, a2ui_encode_answered(&out, NULL), A2UI_OUT_BAD_ARG);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void test_another_line_is_no_answer(ctest_t *test) {
    static const char *const lines[] = {
        "",
        "\n",
        "{}\n",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-7",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-7\"}\n",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-07\"}}\n",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789ABCDEF-7\"}}\n",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-7\"}}\n\n",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-7\"}}x",
        " {\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-7\"}}\n",
        "{\"version\":\"1.1\",\"juiAnswered\":{\"press\":\"0123456789abcdef-7\"}}\n",
        "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":7}}\n",
    };
    for (size_t row = 0; row < PRESS_COUNT(lines); row++) {
        a2ui_press_t press = {9, 9};
        CHECK(test, !a2ui_answered_of(core_str_from_cstr(lines[row]), &press));
        CHECK_EQ_U64(test, press.session, 0);
        CHECK_EQ_U64(test, press.input, 0);
    }
    CHECK(test, !a2ui_answered_of(core_str_from_cstr("{}"), NULL));
}

CTEST_SUITE("a2uiwire_press",
            {"the_number_is_read", test_the_number_is_read},
            {"the_number_is_found_among_others", test_the_number_is_found_among_others},
            {"a_wrong_number_never_loses_the_action", test_a_wrong_number_never_loses_the_action},
            {"a_number_in_another_place_is_no_number", test_a_number_in_another_place_is_no_number},
            {"two_numbers_are_no_number", test_two_numbers_are_no_number},
            {"an_event_without_a_number_has_none", test_an_event_without_a_number_has_none},
            {"the_shared_examples_read_and_write_back_equal", test_the_shared_examples_read_and_write_back_equal},
            {"the_answer_is_one_fixed_line", test_the_answer_is_one_fixed_line},
            {"too_little_room_writes_nothing", test_too_little_room_writes_nothing},
            {"another_line_is_no_answer", test_another_line_is_no_answer})
