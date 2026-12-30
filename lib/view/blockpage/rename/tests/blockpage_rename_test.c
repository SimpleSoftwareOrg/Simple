#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/view/blockpage/rename/blockpage_rename.h"

enum { RENAME_TEST_ARENA = 32768, RENAME_TEST_OUT = 16384, RENAME_TEST_TEXT = 16384, RENAME_TEST_LONG = 1200 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char rename_test_arena[RENAME_TEST_ARENA];
static char rename_test_out[RENAME_TEST_OUT];
static char rename_test_text[RENAME_TEST_TEXT];
static char rename_test_many[RENAME_TEST_LONG + 1];
static blockpage_rename rename_test_state;

static void rename_test_init(core_buf_t *out, core_buf_t *text, const char *key) {
    (void)core_buf_init(out, rename_test_out, sizeof rename_test_out);
    (void)core_buf_init(text, rename_test_text, sizeof rename_test_text);
    rename_test_state = (blockpage_rename){.out = out, .text = text, .key = core_str_from_cstr(key)};
}

static bool rename_test_run(const char *key, const char *json, core_str_t *result) {
    core_arena_t arena;
    static core_buf_t out;
    static core_buf_t text;
    const json_value_t *value = NULL;
    json_limits_t limits = json_limits_default();
    limits.max_depth = 20;
    if (!core_arena_init(&arena, rename_test_arena, sizeof rename_test_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(json), &limits, (json_output_t){&value, NULL}) != JSON_OK) return false;
    rename_test_init(&out, &text, key);
    bool good = blockpage_rename_value(&rename_test_state, value);
    *result = core_buf_str(&out);
    return good;
}

static void t_paths_rooted_relative_and_empty(ctest_t *test) {
    static core_buf_t out;
    static core_buf_t text;
    core_str_t got;
    const char first[] = "\"/b12/waiting/rows\"";
    const char second[] = "\"title\"";
    const char third[] = "\"\"";
    rename_test_init(&out, &text, "b12");
    blockpage_rename_path(&rename_test_state, core_str_from_cstr("/waiting/rows"));
    got = core_buf_str(&out);
    CHECK_EQ_MEM(test, got.ptr, got.len, first, sizeof first - 1);
    core_buf_truncate(&out, 0);
    blockpage_rename_path(&rename_test_state, core_str_from_cstr("title"));
    got = core_buf_str(&out);
    CHECK_EQ_MEM(test, got.ptr, got.len, second, sizeof second - 1);
    core_buf_truncate(&out, 0);
    blockpage_rename_path(&rename_test_state, core_str_from_cstr(""));
    got = core_buf_str(&out);
    CHECK_EQ_MEM(test, got.ptr, got.len, third, sizeof third - 1);
}

static void t_at_path_and_args_templates(ctest_t *test) {
    core_str_t got = {0};
    const char input[] = "{\"text\":{\"@path\":\"/a/b\"},\"plain\":\"${/x}\",\"args\":{\"one\":\"${/p} ${/q} ${r} $\",\"num\":3}}";
    const char want[] = "{\"text\":{\"@path\":\"/b7/a/b\"},\"plain\":\"${/x}\",\"args\":{\"one\":\"${/b7/p} ${/b7/q} ${r} $\",\"num\":3}}";
    CHECK(test, rename_test_run("b7", input, &got));
    CHECK_EQ_MEM(test, got.ptr, got.len, want, sizeof want - 1);
}

static void t_relative_at_path_and_non_string(ctest_t *test) {
    core_str_t got = {0};
    const char input[] = "{\"@path\":\"row\",\"other\":{\"@path\":42},\"list\":[1,true,null]}";
    const char want[] = "{\"@path\":\"row\",\"other\":{\"@path\":42},\"list\":[1,true,null]}";
    CHECK(test, rename_test_run("b3", input, &got));
    CHECK_EQ_MEM(test, got.ptr, got.len, want, sizeof want - 1);
}

static size_t rename_test_nested(char *dest, size_t depth) {
    size_t pos = 0;
    for (size_t index = 0; index < depth; index++) dest[pos++] = '[';
    dest[pos++] = '1';
    for (size_t index = 0; index < depth; index++) dest[pos++] = ']';
    dest[pos] = '\0';
    return pos;
}

static void t_depth_limit_16_and_17(ctest_t *test) {
    char nested[64];
    core_str_t got = {0};
    CHECK(test, rename_test_nested(nested, 16) == 33);
    CHECK(test, rename_test_run("b1", nested, &got));
    CHECK_EQ_MEM(test, got.ptr, got.len, nested, 33);
    CHECK(test, rename_test_nested(nested, 17) == 35);
    CHECK(test, !rename_test_run("b1", nested, &got));
}

static void t_long_template_of_opening_marks(ctest_t *test) {
    static core_buf_t out;
    static core_buf_t text;
    core_arena_t arena;
    const json_value_t *value = NULL;
    size_t pos = 0;
    rename_test_many[pos++] = '{';
    memcpy(rename_test_many + pos, "\"args\":{\"line\":\"", 16);
    pos += 16;
    for (size_t repeat = 0; repeat < 300; repeat++) {
        memcpy(rename_test_many + pos, "${/", 3);
        pos += 3;
    }
    memcpy(rename_test_many + pos, "\"}}", 3);
    pos += 3;
    rename_test_many[pos] = '\0';
    CHECK(test, core_arena_init(&arena, rename_test_arena, sizeof rename_test_arena));
    CHECK(test, json_parse(&arena, (core_str_t){.ptr = rename_test_many, .len = pos}, NULL, (json_output_t){&value, NULL}) == JSON_OK);
    rename_test_init(&out, &text, "b9");
    CHECK(test, blockpage_rename_value(&rename_test_state, value));
    CHECK(test, !core_buf_overflow(&out));
    CHECK_EQ_U64(test, core_buf_len(&out), 17 + 300 * 6 + 3);
}

CTEST_SUITE("blockpage_rename", {"paths_rooted_relative_and_empty", t_paths_rooted_relative_and_empty},
            {"at_path_and_args_templates", t_at_path_and_args_templates},
            {"relative_at_path_and_non_string", t_relative_at_path_and_non_string},
            {"depth_limit_16_and_17", t_depth_limit_16_and_17},
            {"long_template_of_opening_marks", t_long_template_of_opening_marks})
