#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/gitrows/tests/gitrows_kit.h"

#define FIVES "5555555555"

enum { RECORDED_ROWS = 7, LONG_PATH = 5000 };

typedef struct recorded_row {
    core_str_t path;
    uint32_t size;
    gitrows_mode mode;
} recorded_row;

typedef struct row_case {
    gitrows_kit_words words;
    gitrows_answer answer;
    uint32_t size;
} row_case;

static const recorded_row g_recorded[RECORDED_ROWS] = {
    {{"README", 6}, 24, GITROWS_PLAIN},
    {{"empty", 5}, 0, GITROWS_PLAIN},
    {{"lib/odd\tname\nhere", 17}, 13, GITROWS_PLAIN},
    {{"lib/\xd0\xb4\xd0\xb2\xd0\xbe\xd1\x80", 12}, 10, GITROWS_PLAIN},
    {{"link", 4}, 17, GITROWS_LINK},
    {{"other", 5}, 0, GITROWS_REPOSITORY},
    {{"run.sh", 6}, 19, GITROWS_EXECUTABLE},
};

static gitrows_listing g_listing;
static gitrows_row g_row;
static char g_objects[RECORDED_ROWS][GITROWS_OBJECT_LONG];
static char g_paths[3][LONG_PATH + 1];

static gitrows_answer read_first(core_str_t text) {
    memset(&g_listing, 0, sizeof g_listing);
    return gitrows_listing_next(&g_listing, &text, &g_row);
}

static void check_cases(ctest_t *test, const row_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, read_first(gitrows_kit_row(&cases[index].words)), cases[index].answer);
        CHECK_EQ_U64(test, g_row.size, cases[index].size);
        CHECK_EQ_U64(test, g_row.number, 1);
    }
}

static const char *path_of(uint32_t which, size_t length) {
    memset(g_paths[which], 'p', length);
    g_paths[which][length] = '\0';
    return g_paths[which];
}

static void check_recorded(ctest_t *test, core_str_t text, size_t object_length) {
    memset(&g_listing, 0, sizeof g_listing);
    for (uint32_t index = 0; index < RECORDED_ROWS; index++) {
        const recorded_row *wanted = &g_recorded[index];
        CHECK_EQ_U64(test, gitrows_listing_next(&g_listing, &text, &g_row), GITROWS_ROW);
        CHECK_EQ_U64(test, g_row.number, index + 1u);
        CHECK_EQ_U64(test, g_row.mode, wanted->mode);
        CHECK_EQ_U64(test, g_row.size, wanted->size);
        CHECK(test, core_str_eq(g_row.path, wanted->path));
        CHECK_EQ_U64(test, g_row.object.len, object_length);
        if (g_row.object.len == object_length) memcpy(g_objects[index], g_row.object.ptr, object_length);
    }
    CHECK_EQ_U64(test, gitrows_listing_next(&g_listing, &text, &g_row), GITROWS_MORE);
    CHECK_EQ_U64(test, g_row.number, RECORDED_ROWS);
    CHECK(test, gitrows_listing_over(&g_listing));
}

static void t_the_recorded_listing_is_read(ctest_t *test) {
    check_recorded(test, gitrows_kit_short_listing(), GITROWS_OBJECT_SHORT);
    CHECK(test, memcmp(g_objects[0], "0b9c25cd71bd4c6f8d960558c612a58297403327", GITROWS_OBJECT_SHORT) == 0);
    CHECK(test, memcmp(g_objects[5], FIVES FIVES FIVES FIVES, GITROWS_OBJECT_SHORT) == 0);
}

static void t_a_listing_with_long_ids_is_read(ctest_t *test) {
    check_recorded(test, gitrows_kit_long_listing(), GITROWS_OBJECT_LONG);
    CHECK(test, memcmp(g_objects[0], "97047a08", 8) == 0);
    CHECK(test, memcmp(g_objects[5], FIVES FIVES FIVES FIVES FIVES FIVES "5555", GITROWS_OBJECT_LONG) == 0);
}

static void check_odd_path(ctest_t *test, core_str_t text) {
    memset(&g_listing, 0, sizeof g_listing);
    for (uint32_t left = 3; left != 0; left--) {
        CHECK_EQ_U64(test, gitrows_listing_next(&g_listing, &text, &g_row), GITROWS_ROW);
    }
    CHECK_EQ_U64(test, g_row.path.len, 17);
    CHECK(test, core_str_eq(g_row.path, core_str_from_cstr("lib/odd\tname\nhere")));
}

static void t_a_path_with_a_newline_and_a_tab_is_read(ctest_t *test) {
    check_odd_path(test, gitrows_kit_short_listing());
    check_odd_path(test, gitrows_kit_long_listing());
}

static void t_the_limits_of_a_row(ctest_t *test) {
    const char *most = path_of(0, GITROWS_PATH_MOST);
    const char *more = path_of(1, GITROWS_PATH_MOST + 1);
    const row_case cases[] = {
        {{.path = most}, GITROWS_ROW, 5},
        {{.path = more}, GITROWS_PATH_TOO_LONG, 0},
        {{.path = path_of(2, LONG_PATH)}, GITROWS_PATH_TOO_LONG, 0},
        {{.size = "16777216"}, GITROWS_ROW, GITROWS_CONTENT_MOST},
        {{.size = "16777217"}, GITROWS_CONTENT_TOO_LONG, 0},
        {{.size = "4294967296"}, GITROWS_CONTENT_TOO_LONG, 0},
        {{.size = "99999999999999999999"}, GITROWS_CONTENT_TOO_LONG, 0},
        {{.object = GITROWS_KIT_OBJECT GITROWS_KIT_TEN GITROWS_KIT_TEN "aaaa", .path = most}, GITROWS_ROW, 5},
        {{.size = "16777217", .path = more}, GITROWS_PATH_TOO_LONG, 0},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
    CHECK_EQ_U64(test, read_first(gitrows_kit_row(&cases[0].words)), GITROWS_ROW);
    CHECK(test, core_str_eq(g_row.path, core_str_from_cstr(most)));
}

static void t_the_size_stands_in_its_field(ctest_t *test) {
    static const row_case cases[] = {
        {{.size = "1234567"}, GITROWS_ROW, 1234567},
        {{.size = "      0"}, GITROWS_ROW, 0},
        {{.size = "     5"}, GITROWS_BAD_ROW, 0},
        {{.size = "123456"}, GITROWS_BAD_ROW, 0},
        {{.size = "       5"}, GITROWS_BAD_ROW, 0},
        {{.size = "0000005"}, GITROWS_BAD_ROW, 0},
        {{.size = "       "}, GITROWS_BAD_ROW, 0},
        {{.size = "    BAD"}, GITROWS_BAD_ROW, 0},
        {{.size = "999999999999999999999"}, GITROWS_BAD_ROW, 0},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_another_mode_is_refused(ctest_t *test) {
    static const row_case cases[] = {
        {{.mode = "040000", .type = "tree", .size = "      -"}, GITROWS_UNKNOWN_MODE, 0},
        {{.mode = "100664"}, GITROWS_UNKNOWN_MODE, 0},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_mode_type_and_size_belong_together(ctest_t *test) {
    static const row_case cases[] = {
        {{.type = "commit"}, GITROWS_BAD_ROW, 0},
        {{.size = "      -"}, GITROWS_BAD_ROW, 0},
        {{.mode = "160000", .type = "commit"}, GITROWS_BAD_ROW, 0},
        {{.mode = "160000", .size = "      -"}, GITROWS_BAD_ROW, 0},
        {{.mode = "160000", .type = "commit", .size = "      -"}, GITROWS_ROW, 0},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_an_id_of_another_length_is_refused(ctest_t *test) {
    static const row_case cases[] = {
        {{.object = GITROWS_KIT_TEN GITROWS_KIT_TEN GITROWS_KIT_TEN "aaaaaaaaa"}, GITROWS_BAD_ROW, 0},
        {{.object = GITROWS_KIT_OBJECT "a"}, GITROWS_BAD_ROW, 0},
        {{.object = GITROWS_KIT_OBJECT GITROWS_KIT_TEN GITROWS_KIT_TEN "aaa"}, GITROWS_BAD_ROW, 0},
        {{.object = GITROWS_KIT_TEN GITROWS_KIT_TEN GITROWS_KIT_TEN "aaaaaaaaaA"}, GITROWS_BAD_ROW, 0},
        {{.object = GITROWS_KIT_TEN GITROWS_KIT_TEN GITROWS_KIT_TEN "aaaaaaaaag"}, GITROWS_BAD_ROW, 0},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_text_that_is_no_row_is_refused(ctest_t *test) {
    static const row_case no_path = {{.path = ""}, GITROWS_BAD_ROW, 0};
    static const char no_tab[] = "100644 blob " GITROWS_KIT_OBJECT "       5 p";
    char letters[400];
    memset(letters, 'x', sizeof letters);
    check_cases(test, &no_path, 1);
    CHECK_EQ_U64(test, read_first((core_str_t){"", 1}), GITROWS_BAD_ROW);
    CHECK_EQ_U64(test, read_first((core_str_t){no_tab, sizeof no_tab}), GITROWS_BAD_ROW);
    CHECK_EQ_U64(test, read_first((core_str_t){letters, GITROWS_LINE_ROOM - 1}), GITROWS_MORE);
    CHECK_EQ_U64(test, read_first((core_str_t){letters, sizeof letters}), GITROWS_BAD_ROW);
    CHECK_EQ_U64(test, g_row.number, 1);
}

static void check_refused(ctest_t *test, core_str_t *rest) {
    size_t left = rest->len;
    for (uint32_t again = 0; again < 2; again++) {
        CHECK_EQ_U64(test, gitrows_listing_next(&g_listing, rest, &g_row), GITROWS_UNKNOWN_MODE);
        CHECK_EQ_U64(test, g_row.number, 3);
        CHECK_EQ_U64(test, rest->len, left);
        CHECK(test, !gitrows_listing_over(&g_listing));
    }
}

static void t_the_refused_row_is_named_and_stays(ctest_t *test) {
    static const gitrows_kit_words good = {0};
    static const gitrows_kit_words bad = {.mode = "100664"};
    core_str_t rest;
    memset(&g_listing, 0, sizeof g_listing);
    for (uint32_t number = 1; number <= 2; number++) {
        rest = gitrows_kit_row(&good);
        CHECK_EQ_U64(test, gitrows_listing_next(&g_listing, &rest, &g_row), GITROWS_ROW);
        CHECK_EQ_U64(test, g_row.number, number);
    }
    rest = gitrows_kit_row(&bad);
    CHECK_EQ_U64(test, gitrows_listing_next(&g_listing, &rest, &g_row), GITROWS_UNKNOWN_MODE);
    CHECK_EQ_U64(test, g_row.number, 3);
    CHECK(test, g_row.object.len == 0 && g_row.path.len == 0);
    CHECK(test, g_row.size == 0 && g_row.mode == GITROWS_NO_MODE);
    rest = gitrows_kit_row(&good);
    check_refused(test, &rest);
}

static void t_an_empty_listing_is_over(ctest_t *test) {
    CHECK_EQ_U64(test, read_first((core_str_t){"", 0}), GITROWS_MORE);
    CHECK(test, gitrows_listing_over(&g_listing));
    CHECK_EQ_U64(test, read_first((core_str_t){NULL, 0}), GITROWS_MORE);
    CHECK(test, gitrows_listing_over(&g_listing));
    CHECK_EQ_U64(test, g_row.number, 0);
}

CTEST_SUITE("gitrows_listing",
            {"the_recorded_listing_is_read", t_the_recorded_listing_is_read},
            {"a_listing_with_long_ids_is_read", t_a_listing_with_long_ids_is_read},
            {"a_path_with_a_newline_and_a_tab_is_read", t_a_path_with_a_newline_and_a_tab_is_read},
            {"the_limits_of_a_row", t_the_limits_of_a_row},
            {"the_size_stands_in_its_field", t_the_size_stands_in_its_field},
            {"another_mode_is_refused", t_another_mode_is_refused},
            {"mode_type_and_size_belong_together", t_mode_type_and_size_belong_together},
            {"an_id_of_another_length_is_refused", t_an_id_of_another_length_is_refused},
            {"a_text_that_is_no_row_is_refused", t_a_text_that_is_no_row_is_refused},
            {"the_refused_row_is_named_and_stays", t_the_refused_row_is_named_and_stays},
            {"an_empty_listing_is_over", t_an_empty_listing_is_over})
