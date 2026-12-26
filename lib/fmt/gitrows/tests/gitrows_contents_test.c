#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/gitrows/tests/gitrows_kit.h"

enum { TEXT_ROOM = 1024 };

typedef struct wanted_step {
    gitrows_answer answer;
    uint32_t number;
    gitrows_type type;
    uint32_t size;
    core_str_t bytes;
} wanted_step;

static const wanted_step g_recorded[] = {
    {GITROWS_OBJECT, 1, GITROWS_BLOB, 24, {0}},
    {GITROWS_BYTES, 1, GITROWS_BLOB, 24, {"An invented repository.\n", 24}},
    {GITROWS_WHOLE, 1, GITROWS_BLOB, 24, {0}},
    {GITROWS_OBJECT, 2, GITROWS_BLOB, 0, {0}},
    {GITROWS_WHOLE, 2, GITROWS_BLOB, 0, {0}},
    {GITROWS_MISSING, 3, GITROWS_NO_TYPE, 0, {0}},
    {GITROWS_OBJECT, 4, GITROWS_BLOB, 13, {0}},
    {GITROWS_BYTES, 4, GITROWS_BLOB, 13, {"a\0b\n\nmissing\n", 13}},
    {GITROWS_WHOLE, 4, GITROWS_BLOB, 13, {0}},
    {GITROWS_OBJECT, 5, GITROWS_BLOB, 10, {0}},
    {GITROWS_BYTES, 5, GITROWS_BLOB, 10, {"no newline", 10}},
    {GITROWS_WHOLE, 5, GITROWS_BLOB, 10, {0}},
    {GITROWS_MORE, 5, GITROWS_NO_TYPE, 0, {0}},
};

static gitrows_contents g_contents;
static gitrows_piece g_piece;
static char g_text[TEXT_ROOM];

static void begin(void) {
    memset(&g_contents, 0, sizeof g_contents);
}

static core_str_t text_of(const char *object, const char *behind) {
    core_buf_t into;
    gitrows_kit_require(core_buf_init(&into, g_text, sizeof g_text));
    core_buf_put_str(&into, core_str_from_cstr(object));
    core_buf_put_str(&into, core_str_from_cstr(behind));
    gitrows_kit_require(!core_buf_overflow(&into));
    return core_buf_str(&into);
}

static void check_step(ctest_t *test, core_str_t *rest, const wanted_step *wanted) {
    CHECK_EQ_U64(test, gitrows_contents_next(&g_contents, rest, &g_piece), wanted->answer);
    CHECK_EQ_U64(test, g_piece.number, wanted->number);
    CHECK_EQ_U64(test, g_piece.type, wanted->type);
    CHECK_EQ_U64(test, g_piece.size, wanted->size);
    CHECK(test, core_str_eq(g_piece.bytes, wanted->bytes));
}

static void check_first(ctest_t *test, core_str_t text, gitrows_answer answer) {
    wanted_step wanted = {.answer = answer, .number = 1};
    begin();
    check_step(test, &text, &wanted);
    CHECK_EQ_U64(test, g_piece.object.len, 0);
    CHECK_EQ_U64(test, gitrows_contents_next(&g_contents, &text, &g_piece), answer);
    CHECK_EQ_U64(test, g_piece.number, 1);
    CHECK(test, !gitrows_contents_over(&g_contents));
}

static void check_recorded(ctest_t *test, core_str_t text, size_t object_length) {
    begin();
    for (size_t index = 0; index < sizeof g_recorded / sizeof g_recorded[0]; index++) {
        check_step(test, &text, &g_recorded[index]);
        CHECK_EQ_U64(test, g_piece.object.len, g_recorded[index].answer == GITROWS_MORE ? 0 : object_length);
    }
    CHECK(test, gitrows_contents_over(&g_contents));
}

static void t_the_recorded_contents_are_read(ctest_t *test) {
    check_recorded(test, gitrows_kit_short_contents(), GITROWS_OBJECT_SHORT);
    check_recorded(test, gitrows_kit_long_contents(), GITROWS_OBJECT_LONG);
}

static void read_until(core_str_t *rest, gitrows_answer answer, uint64_t number) {
    gitrows_answer given = GITROWS_ROW;
    begin();
    while (given != GITROWS_MORE && (given != answer || g_piece.number != number)) {
        given = gitrows_contents_next(&g_contents, rest, &g_piece);
    }
}

static void t_a_content_may_hold_anything(ctest_t *test) {
    core_str_t rest = gitrows_kit_short_contents();
    read_until(&rest, GITROWS_BYTES, 4);
    CHECK(test, core_str_eq(g_piece.bytes, (core_str_t){"a\0b\n\nmissing\n", 13}));
    CHECK(test, core_str_eq(g_piece.object, core_str_from_cstr("714d558047daa1fa7414c5b47c324d1829dab331")));
    CHECK_EQ_U64(test, gitrows_contents_next(&g_contents, &rest, &g_piece), GITROWS_WHOLE);
}

static void t_a_missing_object_is_named(ctest_t *test) {
    core_str_t rest = gitrows_kit_short_contents();
    read_until(&rest, GITROWS_MISSING, 3);
    CHECK_EQ_U64(test, g_piece.number, 3);
    CHECK(test, core_str_eq(g_piece.object, core_str_from_cstr("0000000000000000000000000000000000000001")));
    CHECK(test, g_piece.type == GITROWS_NO_TYPE && g_piece.size == 0);
    CHECK_EQ_U64(test, gitrows_contents_next(&g_contents, &rest, &g_piece), GITROWS_OBJECT);
    CHECK_EQ_U64(test, g_piece.number, 4);
}

static void t_all_four_types_are_read(ctest_t *test) {
    static const char *const heads[] = {" blob 3\nabc\n", " tree 3\nabc\n", " commit 3\nabc\n", " tag 3\nabc\n"};
    static const gitrows_type types[] = {GITROWS_BLOB, GITROWS_TREE, GITROWS_COMMIT, GITROWS_TAG};
    for (size_t index = 0; index < sizeof heads / sizeof heads[0]; index++) {
        core_str_t rest = text_of(GITROWS_KIT_OBJECT, heads[index]);
        begin();
        check_step(test, &rest, &(wanted_step){GITROWS_OBJECT, 1, types[index], 3, {0}});
        check_step(test, &rest, &(wanted_step){GITROWS_BYTES, 1, types[index], 3, {"abc", 3}});
        check_step(test, &rest, &(wanted_step){GITROWS_WHOLE, 1, types[index], 3, {0}});
        CHECK(test, gitrows_contents_over(&g_contents));
    }
}

static void t_a_wrong_end_of_an_object_is_refused(ctest_t *test) {
    core_str_t rest = text_of(GITROWS_KIT_OBJECT, " blob 2\nabc\n");
    begin();
    check_step(test, &rest, &(wanted_step){GITROWS_OBJECT, 1, GITROWS_BLOB, 2, {0}});
    check_step(test, &rest, &(wanted_step){GITROWS_BYTES, 1, GITROWS_BLOB, 2, {"ab", 2}});
    check_step(test, &rest, &(wanted_step){.answer = GITROWS_BAD_ROW, .number = 1});
    check_step(test, &rest, &(wanted_step){.answer = GITROWS_BAD_ROW, .number = 1});
    CHECK_EQ_U64(test, rest.len, 2);
    CHECK(test, !gitrows_contents_over(&g_contents));
}

static void t_a_content_of_16_mib_is_the_most(ctest_t *test) {
    core_str_t rest = text_of(GITROWS_KIT_OBJECT, " blob 16777216\n");
    begin();
    check_step(test, &rest, &(wanted_step){GITROWS_OBJECT, 1, GITROWS_BLOB, GITROWS_CONTENT_MOST, {0}});
    check_first(test, text_of(GITROWS_KIT_OBJECT, " blob 16777217\n"), GITROWS_CONTENT_TOO_LONG);
    check_first(test, text_of(GITROWS_KIT_OBJECT, " blob 99999999999999999999\n"), GITROWS_CONTENT_TOO_LONG);
}

static void t_a_head_that_is_none_is_refused(ctest_t *test) {
    static const char *const heads[] = {
        "\n",           " ambiguous\n", " missing x\n", " blob\n",   " blob \n",
        " blob  1\n",   " blob -1\n",   " blob 03\n",   " rock 3\n", " blob 999999999999999999999\n",
    };
    char letters[GITROWS_LINE_ROOM];
    for (size_t index = 0; index < sizeof heads / sizeof heads[0]; index++) {
        check_first(test, text_of(GITROWS_KIT_OBJECT, heads[index]), GITROWS_BAD_ROW);
    }
    memset(letters, 'x', sizeof letters);
    check_first(test, text_of("HEAD", " missing\n"), GITROWS_BAD_ROW);
    check_first(test, text_of("", "\n"), GITROWS_BAD_ROW);
    check_first(test, (core_str_t){letters, sizeof letters}, GITROWS_BAD_ROW);
}

static void t_no_contents_are_over(ctest_t *test) {
    core_str_t rest = {NULL, 0};
    begin();
    check_step(test, &rest, &(wanted_step){.answer = GITROWS_MORE});
    CHECK(test, gitrows_contents_over(&g_contents));
}

CTEST_SUITE("gitrows_contents",
            {"the_recorded_contents_are_read", t_the_recorded_contents_are_read},
            {"a_content_may_hold_anything", t_a_content_may_hold_anything},
            {"a_missing_object_is_named", t_a_missing_object_is_named},
            {"all_four_types_are_read", t_all_four_types_are_read},
            {"a_wrong_end_of_an_object_is_refused", t_a_wrong_end_of_an_object_is_refused},
            {"a_content_of_16_mib_is_the_most", t_a_content_of_16_mib_is_the_most},
            {"a_head_that_is_none_is_refused", t_a_head_that_is_none_is_refused},
            {"no_contents_are_over", t_no_contents_are_over})
