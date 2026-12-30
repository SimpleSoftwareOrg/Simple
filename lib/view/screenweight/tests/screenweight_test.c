#include "ctest/ctest.h"
#include "lib/view/screenweight/screenweight.h"

enum { WEIGHT_ARENA_BYTES = 1048576, WEIGHT_PART_BYTES = 32768 };

typedef struct weight_case {
    const char *part;
    uint64_t kept;
    uint64_t sent;
} weight_case;

static const json_value_t *weight_read(const char *text) {
    static _Alignas(16) unsigned char bytes[WEIGHT_ARENA_BYTES];
    static core_arena_t arena;
    const json_value_t *root = NULL;
    (void)core_arena_init(&arena, bytes, sizeof bytes);
    return json_parse(&arena, core_str_from_cstr(text), NULL, (json_output_t){&root, NULL}) == JSON_OK ? root : NULL;
}

static void weight_cases(ctest_t *test, const weight_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        screenweight weight = {0};
        CHECK(test, screenweight_add(&weight, weight_read(cases[index].part)));
        CHECK_EQ_U64(test, weight.kept, cases[index].kept);
        CHECK_EQ_U64(test, weight.sent, cases[index].sent);
    }
}

static void t_each_setting_weighs_as_in_the_renderer(ctest_t *test) {
    static const weight_case cases[] = {
        {"{\"id\":\"abcd\",\"component\":\"Text\"}", 12, 72},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"text\":\"\"}", 36, 144},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"text\":\"abcde\"}", 36, 152},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"text\":\"abcdefghi\"}", 40, 160},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"weight\":1}", 36, 144},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"juiVerbatim\":true}", 28, 152},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"text\":{\"@path\":\"/a\"}}", 32, 160},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"from\":{\"list\":[1,null,\"a\"]}}", 84, 216},
        {"{\"id\":\"abcd\",\"component\":\"Row\",\"children\":[\"a\",\"b\",\"c\"]}", 40, 160},
        {"{\"id\":\"abcd\",\"component\":\"Row\",\"child\":\"a\"}", 32, 152},
        {"{\"id\":\"abcd\",\"component\":\"Row\",\"children\":{\"path\":\"/a/rows\",\"componentId\":\"b\"}}", 28, 152},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"@accessibility\":{\"label\":\"a\",\"hidden\":true}}", 80, 256},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"@accessibility\":{\"label\":{\"@path\":\"title\"}}}", 56, 184},
        {"{\"id\":\"abcd\",\"component\":\"Text\",\"action\":{\"event\":{\"name\":\"go\",\"context\":{\"b\":{\"@path\":\"/c\"}}}}}", 92, 224},
    };
    weight_cases(test, cases, sizeof cases / sizeof *cases);
}

static uint64_t weight_kept(const char *value) {
    static char part[WEIGHT_PART_BYTES];
    screenweight weight = {0};
    core_buf_t out;
    (void)core_buf_init(&out, part, sizeof part);
    core_buf_put_str(&out, core_str_from_cstr("{\"text\":"));
    core_buf_put_str(&out, core_str_from_cstr(value));
    core_buf_put_str(&out, core_str_from_cstr("}"));
    return screenweight_add(&weight, weight_read(core_buf_cstr(&out))) ? weight.kept : 0;
}

static void t_a_function_is_two_steps_and_a_text_weighs_once(ctest_t *test) {
    CHECK_EQ_U64(test, weight_kept("{\"@call\":\"juiAdd\",\"args\":{\"a\":{\"@path\":\"cents\"},\"b\":{\"@path\":\"other\"}}}"), 88);
    CHECK_EQ_U64(test, weight_kept("{\"@call\":\"juiAdd\",\"args\":{\"a\":{\"@path\":\"cents\"},\"b\":{\"@path\":\"cents\"}}}"), 84);
    CHECK_EQ_U64(test, weight_kept("{\"@call\":\"required\"}"), 44);
    CHECK_EQ_U64(test, weight_kept("{\"@call\":\"@index\",\"args\":{}}"), 44);
}

static uint64_t weight_pattern(const char *words) {
    static char text[WEIGHT_PART_BYTES / 2];
    core_buf_t out;
    (void)core_buf_init(&out, text, sizeof text);
    core_buf_put_str(&out, core_str_from_cstr("{\"@call\":\"formatString\",\"args\":{\"value\":\""));
    core_buf_put_str(&out, core_str_from_cstr(words));
    core_buf_put_str(&out, core_str_from_cstr("\"}}"));
    return weight_kept(core_buf_cstr(&out));
}

static void t_a_template_weighs_what_it_becomes(ctest_t *test) {
    CHECK_EQ_U64(test, weight_pattern("${/a}"), 80);
    CHECK_EQ_U64(test, weight_pattern("On ${/a}: at 5"), 104);
    CHECK_EQ_U64(test, weight_pattern("${juiAdd(a: x, b: 7)}"), 136);
    CHECK_EQ_U64(test, weight_pattern("${juiPick(value: ${x}, yes: 'A, b', no: true)}"), 152);
    CHECK_EQ_U64(test, weight_pattern("\\\\${a}"), 92);
}

static void t_a_template_that_is_no_template_has_a_weight_too(ctest_t *test) {
    CHECK(test, weight_pattern("") > 0);
    CHECK(test, weight_pattern("${") > 0);
    CHECK(test, weight_pattern("${}") > 0);
    CHECK(test, weight_pattern("${a(b: 'c") > 0);
    CHECK(test, weight_pattern("${a(b: 'c\\\\") > 0);
    CHECK(test, weight_pattern("${)}:(,") > 0);
    CHECK_EQ_U64(test, weight_pattern("${${${${${${${${${${${${${${${${${a"), 0);
}

static void t_a_value_too_deep_has_no_weight(ctest_t *test) {
    screenweight weight = {0};
    CHECK(test, screenweight_add(&weight, weight_read("{\"a\":[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]}")));
    CHECK(test, !screenweight_add(&weight, weight_read("{\"a\":[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]}")));
}

static void t_a_part_is_too_deep_behind_16_levels_itself_counted(ctest_t *test) {
    CHECK(test, !screenweight_deep(weight_read("{}")));
    CHECK(test, !screenweight_deep(weight_read("{\"a\":[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]],\"b\":[[1],[1],[1],[1],[1],[1],[1],[1],[1],[1],[1],[1],[1],[1],[1]]}")));
    CHECK(test, screenweight_deep(weight_read("{\"a\":[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]}")));
    CHECK(test, screenweight_deep(weight_read("{\"b\":1,\"a\":[2,[[[[[[[[[[[[[[{\"c\":{}}]]]]]]]]]]]]]]]}")));
}

static bool weight_stands(const char *value, size_t values, size_t settings) {
    static char part[WEIGHT_PART_BYTES];
    screenweight weight = {.kept = SCREENWEIGHT_PART_MAX};
    core_buf_t out;
    (void)core_buf_init(&out, part, sizeof part);
    for (size_t setting = 0; setting < settings; setting++) {
        core_buf_put_str(&out, core_str_from_cstr(setting == 0 ? "{\"text_" : ",\"text_"));
        core_buf_put_u64(&out, setting);
        core_buf_put_str(&out, core_str_from_cstr("\":["));
        for (size_t index = 0; index < values; index++) {
            if (index > 0) core_buf_put_char(&out, ',');
            core_buf_put_str(&out, core_str_from_cstr(value));
        }
        core_buf_put_str(&out, core_str_from_cstr("]"));
    }
    core_buf_put_str(&out, core_str_from_cstr("}"));
    return screenweight_add(&weight, weight_read(core_buf_cstr(&out)));
}

static void t_a_setting_has_at_most_768_steps_and_256_values_at_once(ctest_t *test) {
    const char *not_yet = "{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"a\"}}}";
    CHECK(test, weight_stands("null", 255, 1));
    CHECK(test, !weight_stands("null", 256, 1));
    CHECK(test, weight_stands(not_yet, 191, 1));
    CHECK(test, !weight_stands(not_yet, 192, 1));
}

static void t_a_part_weighs_at_most_16384_bytes(ctest_t *test) {
    CHECK(test, weight_stands("null", 255, 7));
    CHECK(test, !weight_stands("null", 255, 8));
}

static uint64_t weight_written(const char *value, uint64_t path) {
    screenweight_bulk bulk;
    return screenweight_bulk_under(&bulk, weight_read(value), path) ? bulk.written : 0;
}

static void t_data_weighs_its_path_and_its_text(ctest_t *test) {
    CHECK_EQ_U64(test, weight_written("{}", 0), 56);
    CHECK_EQ_U64(test, weight_written("{}", 1), 64);
    CHECK_EQ_U64(test, weight_written("\"abcdefgh\"", 0), 64);
    CHECK_EQ_U64(test, weight_written("\"abcdefghi\"", 0), 72);
    CHECK_EQ_U64(test, weight_written("{\"rows\":[]}", 3), 64 + 64);
    CHECK_EQ_U64(test, weight_written("{\"rows\":[{\"id\":\"abc\",\"n\":5,\"t\":true}]}", 3), 64 + 64 + 72 + 80 + 72 + 72);
    CHECK_EQ_U64(test, weight_written("{\"a/b~cdef\":1}", 0), 56 + 72);
    CHECK_EQ_U64(test, weight_written("[1,1,1,1,1,1,1,1,1,1,1]", 5), 64 + 10 * 64 + 64);
    CHECK_EQ_U64(test, weight_written("[1,1,1,1,1,1,1,1,1,1,1]", 6), 64 + 10 * 64 + 72);
}

CTEST_SUITE("screenweight", {"data_weighs_its_path_and_its_text", t_data_weighs_its_path_and_its_text},
            {"each_setting_weighs_as_in_the_renderer", t_each_setting_weighs_as_in_the_renderer},
            {"a_function_is_two_steps_and_a_text_weighs_once", t_a_function_is_two_steps_and_a_text_weighs_once},
            {"a_template_weighs_what_it_becomes", t_a_template_weighs_what_it_becomes},
            {"a_template_that_is_no_template_has_a_weight_too", t_a_template_that_is_no_template_has_a_weight_too},
            {"a_setting_has_at_most_768_steps_and_256_values_at_once", t_a_setting_has_at_most_768_steps_and_256_values_at_once},
            {"a_part_weighs_at_most_16384_bytes", t_a_part_weighs_at_most_16384_bytes},
            {"a_part_is_too_deep_behind_16_levels_itself_counted", t_a_part_is_too_deep_behind_16_levels_itself_counted},
            {"a_value_too_deep_has_no_weight", t_a_value_too_deep_has_no_weight})
