#include "ctest/ctest.h"
#include "lib/view/screenweight/screenweight.h"

enum { WEIGHT_ARENA_BYTES = 65536 };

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
    return json_parse(&arena, core_str_from_cstr(text), NULL, &root, NULL) == JSON_OK ? root : NULL;
}

static void t_each_setting_has_its_weight(ctest_t *test) {
    static const weight_case cases[] = {
        {"{}", 15, 64},
        {"{\"id\":\"abcd\",\"component\":\"Text\"}", 15, 72},
        {"{\"text\":\"\"}", 31, 156},
        {"{\"text\":\"abcde\"}", 39, 164},
        {"{\"weight\":1}", 39, 166},
        {"{\"text\":{\"@path\":\"/a\"}}", 43, 168},
        {"{\"children\":[\"a\",\"b\",\"c\"]}", 40, 169},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        screenweight weight = {0};
        CHECK(test, screenweight_add(&weight, weight_read(cases[index].part)));
        CHECK_EQ_U64(test, weight.kept, cases[index].kept);
        CHECK_EQ_U64(test, weight.sent, cases[index].sent);
    }
}

static uint64_t weight_kept(const char *part) {
    screenweight weight = {0};
    return screenweight_add(&weight, weight_read(part)) ? weight.kept : 0;
}

static void t_a_template_and_an_action_weigh_more_than_a_text(ctest_t *test) {
    uint64_t path = weight_kept("{\"text\":{\"@path\":\"/a\"}}");
    uint64_t one = weight_kept("{\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${/a}\"}}}");
    uint64_t two = weight_kept("{\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${/a}${/b}\"}}}");
    uint64_t date = weight_kept("{\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${formatDate(value:${/a})}\"}}}");
    CHECK(test, path > weight_kept("{\"text\":\"/a\"}"));
    CHECK(test, one > path);
    CHECK(test, two >= one + 16);
    CHECK(test, date >= two + 16);
    CHECK(test, weight_kept("{\"action\":{\"event\":{\"name\":\"a\",\"context\":{\"b\":{\"@path\":\"/c\"}}}}}") > one);
}

static void t_a_text_weighs_once_in_a_setting_and_a_call_is_one_step(ctest_t *test) {
    uint64_t one = weight_kept("{\"text\":{\"@call\":\"juiAdd\",\"args\":{\"a\":{\"@path\":\"cents\"},\"b\":{\"@path\":\"other\"}}}}");
    uint64_t same = weight_kept("{\"text\":{\"@call\":\"juiAdd\",\"args\":{\"a\":{\"@path\":\"cents\"},\"b\":{\"@path\":\"cents\"}}}}");
    CHECK_EQ_U64(test, one, 15 + 8 + 5 * 8 + 8 + 8 + 4 + 4 + 8 + 8 + 4 + 8);
    CHECK_EQ_U64(test, same, one - 8);
    CHECK_EQ_U64(test, weight_kept("{\"text\":\"same\",\"label\":\"same\"}"), 15 + 2 * (8 + 8 + 4));
}

static void t_a_number_in_a_template_weighs_as_a_number(ctest_t *test) {
    uint64_t path = weight_kept("{\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiAdd(a: x, b: y)}\"}}}");
    uint64_t number = weight_kept("{\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiAdd(a: x, b: 7)}\"}}}");
    CHECK_EQ_U64(test, number, path + 8);
}

static void t_a_value_too_deep_has_no_weight(ctest_t *test) {
    screenweight weight = {0};
    CHECK(test, screenweight_add(&weight, weight_read("{\"a\":[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]}")));
    CHECK(test, !screenweight_add(&weight, weight_read("{\"a\":[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]}")));
}

static bool weight_stands(size_t signs, size_t settings) {
    static char part[WEIGHT_ARENA_BYTES / 2];
    screenweight weight = {.kept = SCREENWEIGHT_PART_MAX};
    core_buf_t out;
    (void)core_buf_init(&out, part, sizeof part);
    core_buf_put_str(&out, core_str_from_cstr("{"));
    for (size_t setting = 0; setting < settings; setting++) {
        core_buf_put_str(&out, core_str_from_cstr(setting == 0 ? "\"text_" : ",\"text_"));
        core_buf_put_u64(&out, setting);
        core_buf_put_str(&out, core_str_from_cstr("\":{\"@call\":\""));
        for (size_t sign = 0; sign < signs; sign++) core_buf_put_char(&out, ':');
        core_buf_put_str(&out, core_str_from_cstr("\"}"));
    }
    core_buf_put_str(&out, core_str_from_cstr("}"));
    return screenweight_add(&weight, weight_read(core_buf_cstr(&out)));
}

static void t_a_setting_has_at_most_768_steps_and_a_part_16384_bytes(ctest_t *test) {
    CHECK(test, weight_stands(382, 1));
    CHECK(test, !weight_stands(383, 1));
    CHECK(test, weight_stands(116, 8));
    CHECK(test, !weight_stands(120, 8));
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
            {"each_setting_has_its_weight", t_each_setting_has_its_weight},
            {"a_template_and_an_action_weigh_more_than_a_text", t_a_template_and_an_action_weigh_more_than_a_text},
            {"a_text_weighs_once_in_a_setting_and_a_call_is_one_step", t_a_text_weighs_once_in_a_setting_and_a_call_is_one_step},
            {"a_number_in_a_template_weighs_as_a_number", t_a_number_in_a_template_weighs_as_a_number},
            {"a_setting_has_at_most_768_steps_and_a_part_16384_bytes", t_a_setting_has_at_most_768_steps_and_a_part_16384_bytes},
            {"a_value_too_deep_has_no_weight", t_a_value_too_deep_has_no_weight})
