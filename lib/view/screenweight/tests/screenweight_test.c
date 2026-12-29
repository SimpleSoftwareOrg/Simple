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
        {"{\"text\":\"\"}", 47, 172},
        {"{\"text\":\"abcde\"}", 55, 180},
        {"{\"weight\":1}", 55, 182},
        {"{\"text\":{\"@path\":\"/a\"}}", 67, 192},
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
    CHECK(test, two >= one + 40);
    CHECK(test, date >= two + 40);
    CHECK(test, weight_kept("{\"action\":{\"event\":{\"name\":\"a\",\"context\":{\"b\":{\"@path\":\"/c\"}}}}}") > one);
}

static void t_a_value_too_deep_has_no_weight(ctest_t *test) {
    screenweight weight = {0};
    CHECK(test, screenweight_add(&weight, weight_read("{\"a\":[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]}")));
    CHECK(test, !screenweight_add(&weight, weight_read("{\"a\":[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]}")));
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
            {"a_value_too_deep_has_no_weight", t_a_value_too_deep_has_no_weight})
