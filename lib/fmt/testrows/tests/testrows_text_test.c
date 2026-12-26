#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/testrows/tests/testrows_kit.h"

#define ROOT TESTROWS_KIT_ROOT
#define HASH "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

enum { SOURCE_BYTES = 70000 };

typedef struct text_row {
    const char *source;
    const char *wanted;
} text_row;

typedef struct place_row {
    const char *word;
    const char *file;
    uint32_t line;
    uint32_t column;
    const char *path;
} place_row;

static testrows_scan scan;
static char source[SOURCE_BYTES];

static core_str_t joined(const char *before, const char *middle, const char *after) {
    core_buf_t into;
    if (!core_buf_init(&into, source, sizeof source)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&into, core_str_from_cstr(before));
    core_buf_put_str(&into, core_str_from_cstr(middle));
    core_buf_put_str(&into, core_str_from_cstr(after));
    return core_buf_str(&into);
}

static bool one_row(testrows_form form, core_str_t text, testrows_row *row) {
    return testrows_begin(&scan, form, testrows_kit_given()) && (testrows_feed(&scan, &text, row) || testrows_finish(&scan, row));
}

static void t_the_root_goes_away(ctest_t *test) {
    static const text_row rows[] = {
        {"x " ROOT "/lib/a.c", "x lib/a.c"},
        {"\"" ROOT "/a\" " ROOT "/b", "\"a\" b"},
        {"x" ROOT "/lib/a.c", "x" ROOT "/lib/a.c"},
        {"9" ROOT "/a _" ROOT "/a ." ROOT "/a", "9" ROOT "/a _" ROOT "/a ." ROOT "/a"},
        {ROOT "s/a", ROOT "s/a"},
        {ROOT, ROOT},
        {ROOT "//a", "/a"},
    };
    testrows_row row;
    for (size_t turn = 0; turn < sizeof rows / sizeof rows[0]; turn++) {
        CHECK(test, one_row(TESTROWS_COMPILER, joined("a.c:1:1: error: ", rows[turn].source, "\n"), &row));
        CHECK_EQ_MEM(test, row.text.ptr, row.text.len, rows[turn].wanted, strlen(rows[turn].wanted));
    }
}

static void t_a_root_may_end_with_a_stroke_or_be_empty(ctest_t *test) {
    static const char *const roots[] = {"/w//", "/", ""};
    static const char *const wanted[] = {"b /c", "/w/b /c", "/w/b /c"};
    testrows_row row;
    for (size_t turn = 0; turn < sizeof roots / sizeof roots[0]; turn++) {
        core_str_t rest = core_str_from_cstr("a.c:1:1: error: /w/b /c\n");
        CHECK(test, testrows_begin(&scan, TESTROWS_COMPILER, (testrows_given){{NULL, 0}, core_str_from_cstr(roots[turn])}));
        CHECK(test, testrows_feed(&scan, &rest, &row));
        CHECK_EQ_MEM(test, row.text.ptr, row.text.len, wanted[turn], strlen(wanted[turn]));
    }
}

static void t_a_text_is_cut_at_a_sign(ctest_t *test) {
    static const struct {
        size_t letters;
        const char *behind;
        size_t length;
    } rows[] = {{400, "", 400},         {400, "a", 400},        {399, "\xd0\xb6", 399},         {398, "\xd0\xb6", 400},
                {397, "\xe2\x82\xac", 400}, {398, "\xe2\x82\xac", 398}, {399, "\xe2\x82\xac", 399}, {397, "\xf0\x9f\x8d\xb5", 397}};
    static char letters[TESTROWS_TEXT_BYTES + 1];
    testrows_row row;
    for (size_t turn = 0; turn < sizeof rows / sizeof rows[0]; turn++) {
        memset(letters, 0, sizeof letters);
        memset(letters, 'a', rows[turn].letters);
        CHECK(test, one_row(TESTROWS_COMPILER, joined("a.c:1:1: error: ", letters, rows[turn].behind), &row));
        CHECK_EQ_U64(test, row.text.len, rows[turn].length);
        CHECK(test, core_str_starts_with(joined(letters, rows[turn].behind, ""), row.text));
    }
}

static const place_row places[] = {
    {"a.c", "", 0, 0, "a.c"},
    {"a.c:3", "a.c", 3, 0, "a.c"},
    {"a.c:3:4", "a.c", 3, 4, "a.c"},
    {"././a.c:3:4", "a.c", 3, 4, "a.c"},
    {ROOT "/./a.c:1:2", "a.c", 1, 2, "a.c"},
    {"a:1:2:3:4", "a:1:2", 3, 4, "a:1:2"},
    {":3:4", "", 3, 4, ""},
    {"a.c:4294967295", "a.c", UINT32_MAX, 0, "a.c"},
    {"a.c:4294967296", "", 0, 0, "a.c:4294967296"},
    {"a.c:", "", 0, 0, "a.c:"},
    {"a.c:x:4", "a.c:x", 4, 0, "a.c:x"},
    {"a.c:0:4", "", 0, 0, "a.c"},
};

static void expect_place(ctest_t *test, const testrows_row *row, const place_row *wanted) {
    CHECK_EQ_MEM(test, row->file.ptr, row->file.len, wanted->file, strlen(wanted->file));
    CHECK_EQ_U64(test, row->line, wanted->line);
    CHECK_EQ_U64(test, row->column, wanted->column);
}

static void t_a_place_is_read(ctest_t *test) {
    testrows_row row;
    for (size_t turn = 0; turn < sizeof places / sizeof places[0]; turn++) {
        CHECK(test, one_row(TESTROWS_TESTS, joined("{\"id\":\"k/a\",\"status\":\"fail\",\"reason\":\"1 of 2; first: ", places[turn].word, ": x\"}\n"), &row));
        expect_place(test, &row, &places[turn]);
    }
}

static void t_a_finding_has_a_path_and_no_line(ctest_t *test) {
    testrows_row row;
    for (size_t turn = 0; turn < sizeof places / sizeof places[0]; turn++) {
        place_row wanted = {places[turn].word, places[turn].path, 0, 0, NULL};
        CHECK(test, one_row(TESTROWS_CHECKS,
                            joined("{\"check\":\"c\",\"version\":\"" HASH "\",\"said\":\"red\",\"ms\":1,\"findings\":[{\"key\":\"" HASH "\",\"file\":\"",
                                   places[turn].word, "\"}]}\n"),
                            &row));
        expect_place(test, &row, &wanted);
    }
}

static void t_a_path_of_256_bytes_is_the_longest(ctest_t *test) {
    static char path[TESTROWS_FILE_BYTES + 2];
    testrows_row row;
    memset(path, 'a', TESTROWS_FILE_BYTES);
    CHECK(test, one_row(TESTROWS_COMPILER, joined(ROOT "/", path, ":1:2: error: x\n"), &row));
    CHECK_EQ_U64(test, row.file.len, TESTROWS_FILE_BYTES);
    path[TESTROWS_FILE_BYTES] = 'a';
    CHECK(test, one_row(TESTROWS_COMPILER, joined("", path, ":1:2: error: x\n"), &row));
    CHECK_EQ_U64(test, row.file.len, 0);
    CHECK_EQ_U64(test, row.line, 1);
}

static void t_the_place_of_a_sanitizer_is_the_last_one(ctest_t *test) {
    static const place_row rows[] = {
        {"exited with status 1 before reporting; UBSan: x at b.c:9 y at a.c:3 pour", "a.c", 3, 0, NULL},
        {"exited with status 1 before reporting; UBSan: x; no frame in product code", "", 0, 0, NULL},
        {"1 of 1 checks failed; first: b.c: x; AddressSanitizer: SEGV at a.c:3:7 pour", "a.c", 3, 7, NULL},
        {"1 of 1 checks failed; first: b.c:9: x at a.c:3", "b.c", 9, 0, NULL},
    };
    testrows_row row;
    for (size_t turn = 0; turn < sizeof rows / sizeof rows[0]; turn++) {
        CHECK(test, one_row(TESTROWS_TESTS, joined("{\"id\":\"k/a\",\"status\":\"fail\",\"reason\":\"", rows[turn].word, "\"}\n"), &row));
        expect_place(test, &row, &rows[turn]);
    }
}

static void t_a_line_of_a_compiler(ctest_t *test) {
    static const text_row rows[] = {
        {"a.c:1:2: error: b.c:3:4: fatal error: x\n", "error fail " TESTROWS_KIT_TARGET " - a.c:1:2 | b.c:3:4: fatal error: x\n"},
        {"a.c: error: x\n", "error fail " TESTROWS_KIT_TARGET " - -:0:0 | a.c: error: x\n"},
        {"a.c:1:2: error: x", "error fail " TESTROWS_KIT_TARGET " - a.c:1:2 | x\n"},
        {" a.c:1:2: error: x\n", ""},
        {"12 | f(\"a.c:1:2: error: x\")\n", ""},
        {"error: unknown warning option '-Wnonsense' [-Werror,-Wunknown-warning-option]\n",
         "error fail " TESTROWS_KIT_TARGET " - -:0:0 | error: unknown warning option '-Wnonsense' [-Werror,-Wunknown-warning-option]\n"},
        {"error: unable to open output file 'none/x.o': 'No such file or directory'\n1 error generated.\n",
         "error fail " TESTROWS_KIT_TARGET " - -:0:0 | error: unable to open output file 'none/x.o': 'No such file or directory'\n"},
        {"fatal error: a.c:1:2: error: x\n", "error fail " TESTROWS_KIT_TARGET " - -:0:0 | fatal error: a.c:1:2: error: x\n"},
        {"<command line>:1:9: error: x\n", "error fail " TESTROWS_KIT_TARGET " - <command line>:1:9 | x\n"},
        {"<command line>:1:9: warning: x: error: y\n", ""},
        {"<command line: error: x\n", ""},
        {" error: x\n", ""},
        {"warning: x: error: y\n", ""},
        {": error: x\n", ""},
        {"a.c:1:2: warning: x: error: y\n", ""},
        {"a.c:1:2: note: x\nIn file included from a.c:3:\n", ""},
        {"", ""},
    };
    for (size_t turn = 0; turn < sizeof rows / sizeof rows[0]; turn++) {
        CHECK_EQ_STR(test, testrows_kit_rows(TESTROWS_COMPILER, core_str_from_cstr(rows[turn].source), TESTROWS_KIT_WHOLE), rows[turn].wanted);
    }
}

static void t_the_head_of_a_long_line_counts(ctest_t *test) {
    static const char line[] = "a.c:1:2: error: x";
    core_str_t text = {source, sizeof source};
    testrows_row row;
    memset(source, 'y', sizeof source);
    memcpy(source, line, sizeof line - 1u);
    source[sizeof source - 1u] = '\n';
    CHECK(test, one_row(TESTROWS_COMPILER, text, &row));
    CHECK_EQ_U64(test, row.line, 1);
    CHECK_EQ_U64(test, row.text.len, TESTROWS_TEXT_BYTES);
    memset(source, 'y', TESTROWS_ROOM);
    memcpy(source + TESTROWS_ROOM, line, sizeof line - 1u);
    CHECK_EQ_STR(test, testrows_kit_rows(TESTROWS_COMPILER, text, TESTROWS_KIT_WHOLE), "");
}

static void t_nothing_works_without_a_beginning(ctest_t *test) {
    testrows_given given = testrows_kit_given();
    core_str_t rest = core_str_from_cstr("a.c:1:2: error: x\n");
    testrows_row row;
    CHECK(test, !testrows_begin(NULL, TESTROWS_TESTS, given));
    CHECK(test, !testrows_begin(&scan, (testrows_form)0, given));
    CHECK(test, !testrows_begin(&scan, (testrows_form)(TESTROWS_COMPILER + 1), given));
    CHECK(test, !testrows_begin(&scan, TESTROWS_TESTS, (testrows_given){{source, TESTROWS_TARGET_BYTES + 1}, given.root}));
    CHECK(test, !testrows_begin(&scan, TESTROWS_TESTS, (testrows_given){given.target, {source, TESTROWS_ROOT_BYTES + 1}}));
    CHECK(test, !testrows_feed(&scan, &rest, &row));
    CHECK(test, !testrows_finish(&scan, &row));
}

static void t_nothing_works_behind_the_end(ctest_t *test) {
    static const char line[] = "a.c:1:2: error: x\n";
    core_str_t rest = core_str_from_cstr(line);
    testrows_row row;
    CHECK(test, testrows_begin(&scan, TESTROWS_COMPILER, testrows_kit_given()));
    CHECK_EQ_U64(test, testrows_feed(NULL, &rest, &row), 0);
    CHECK_EQ_U64(test, testrows_feed(&scan, NULL, &row), 0);
    CHECK_EQ_U64(test, testrows_feed(&scan, &rest, NULL), 0);
    CHECK_EQ_U64(test, testrows_finish(NULL, &row), 0);
    CHECK_EQ_U64(test, testrows_finish(&scan, NULL), 0);
    CHECK_EQ_U64(test, testrows_feed(&scan, &rest, &row), 1);
    CHECK_EQ_U64(test, testrows_finish(&scan, &row), 0);
    rest = core_str_from_cstr(line);
    CHECK_EQ_U64(test, testrows_feed(&scan, &rest, &row), 0);
    CHECK_EQ_U64(test, testrows_finish(&scan, &row), 0);
}

static void t_each_status_has_a_word(ctest_t *test) {
    static const char *const words[] = {"", "pass", "fail", "crash", "timeout", "skip", "not_run", "left_out", ""};
    for (size_t status = 0; status < sizeof words / sizeof words[0]; status++) {
        CHECK(test, core_str_eq(testrows_status_word((testrows_status)status), core_str_from_cstr(words[status])));
    }
}

CTEST_SUITE("testrows_text", {"the_root_goes_away", t_the_root_goes_away},
            {"a_root_may_end_with_a_stroke_or_be_empty", t_a_root_may_end_with_a_stroke_or_be_empty},
            {"a_text_is_cut_at_a_sign", t_a_text_is_cut_at_a_sign},
            {"a_place_is_read", t_a_place_is_read},
            {"a_finding_has_a_path_and_no_line", t_a_finding_has_a_path_and_no_line},
            {"a_path_of_256_bytes_is_the_longest", t_a_path_of_256_bytes_is_the_longest},
            {"the_place_of_a_sanitizer_is_the_last_one", t_the_place_of_a_sanitizer_is_the_last_one},
            {"a_line_of_a_compiler", t_a_line_of_a_compiler},
            {"the_head_of_a_long_line_counts", t_the_head_of_a_long_line_counts},
            {"nothing_works_without_a_beginning", t_nothing_works_without_a_beginning},
            {"nothing_works_behind_the_end", t_nothing_works_behind_the_end},
            {"each_status_has_a_word", t_each_status_has_a_word})
