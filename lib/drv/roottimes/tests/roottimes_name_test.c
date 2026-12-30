#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/roottimes/src/roottimes_internal.h"

enum { LINE_BYTES = 256 };

static endpoints_state table;
static char line[LINE_BYTES];

static endpoints_text text_put(const char *text) {
    endpoints_text put = {.start = table.texts.used, .bytes = (uint16_t)strlen(text)};
    memcpy(table.texts.bytes + put.start, text, put.bytes);
    table.texts.used += put.bytes;
    return put;
}

static void table_ready(void) {
    memset(&table, 0, sizeof table);
    table.menu.actions[0] = (endpoints_action){.family = text_put("calendar"), .name = text_put("upcoming"), .tool = text_put("calendar_upcoming")};
    table.menu.actions[1] = (endpoints_action){.family = text_put("money"), .name = text_put("get"), .tool = text_put("money_get")};
    table.menu.action_count = 2;
}

static core_str_t named(const char *body) {
    root_times_asked asked;
    core_buf_t name;
    if (!core_buf_init(&name, line, sizeof line)) return (core_str_t){NULL, 0};
    root_times_read(core_str_from_cstr(body), &asked);
    root_times_name(&table, &asked, &name);
    return core_buf_str(&name);
}

static void t_a_call_is_named_after_the_table(ctest_t *test) {
    static const struct {
        const char *body;
        const char *name;
    } rows[] = {
        {"{\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":{\"action\":\"upcoming\"}}}", "calendar.upcoming"},
        {"{\"params\":{\"arguments\":{\"action\":\"get\"},\"name\":\"money\"},\"method\":\"tools/call\"}", "money.get"},
        {"{\"method\":\"tools/call\",\"params\":{\"name\":\"money_get\",\"arguments\":{}}}", "money.get"},
        {"{\"method\":\"tools/list\",\"id\":1}", "tools/list"},
        {"{\"method\":\"initialize\"}", "initialize"},
    };
    table_ready();
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        core_str_t name = named(rows[index].body);
        CHECK_EQ_MEM(test, name.ptr, name.len, rows[index].name, strlen(rows[index].name));
    }
}

static void t_words_of_the_caller_never_become_a_name(ctest_t *test) {
    static const struct {
        const char *body;
        const char *name;
    } rows[] = {
        {"{\"method\":\"someone@example.org\"}", "other"},
        {"", "other"},
        {"[1,2", "other"},
        {"{\"method\":\"tools/call\",\"params\":{\"name\":\"someone\",\"arguments\":{\"action\":\"upcoming\"}}}", "tools/call"},
        {"{\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":{\"action\":\"someone\"}}}", "tools/call"},
        {"{\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":{\"who\":{\"action\":\"upcoming\"}}}}", "tools/call"},
        {"{\"method\":\"tools/call\",\"params\":{\"arguments\":{\"name\":\"money\",\"action\":\"get\"}}}", "tools/call"},
    };
    table_ready();
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        core_str_t name = named(rows[index].body);
        CHECK_EQ_MEM(test, name.ptr, name.len, rows[index].name, strlen(rows[index].name));
    }
}

static void t_a_tap_is_named_only_when_the_table_holds_it(ctest_t *test) {
    static const struct {
        const char *tap;
        const char *name;
    } rows[] = {{"money.get", "money.get"}, {"money.someone", "other"}, {"money", "other"}, {".", "other"}, {"", "other"}};
    table_ready();
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        core_buf_t name;
        CHECK(test, core_buf_init(&name, line, sizeof line));
        root_times_tap_name(&table, core_str_from_cstr(rows[index].tap), &name);
        CHECK_EQ_STR(test, core_buf_cstr(&name), rows[index].name);
    }
}

static void t_a_damaged_table_names_nothing(ctest_t *test) {
    static const char BODY[] = "{\"method\":\"tools/call\",\"params\":{\"name\":\"calendar\",\"arguments\":{\"action\":\"upcoming\"}}}";
    core_str_t name;
    table_ready();
    table.menu.action_count = UINT16_MAX;
    table.menu.actions[0].name.start = UINT32_MAX;
    name = named(BODY);
    CHECK_EQ_MEM(test, name.ptr, name.len, "tools/call", 10);
}

CTEST_SUITE("roottimes_name",
            {"a_call_is_named_after_the_table", t_a_call_is_named_after_the_table},
            {"words_of_the_caller_never_become_a_name", t_words_of_the_caller_never_become_a_name},
            {"a_tap_is_named_only_when_the_table_holds_it", t_a_tap_is_named_only_when_the_table_holds_it},
            {"a_damaged_table_names_nothing", t_a_damaged_table_names_nothing})
