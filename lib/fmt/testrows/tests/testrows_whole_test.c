#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/testrows/tests/testrows_kit.h"

#define TARGET TESTROWS_KIT_TARGET
#define HASH "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define LETTERS_64 "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
#define LETTERS_256 LETTERS_64 LETTERS_64 LETTERS_64 LETTERS_64
#define CASE(name, status, reason) "{\"id\":\"" name "\",\"status\":\"" status "\",\"asserts\":1,\"reason\":\"" reason "\"}\n"
#define GOOD CASE("k/a", "pass", "")
#define GOOD_ROW "test pass " TARGET " k/a -:0:0 | -\n"
#define LAST(total, passed) "{\"summary\":{\"total\":" total ",\"passed\":" passed "}}\n"
#define CHECKED(version, said, time, findings) \
    "{\"check\":\"c\",\"version\":\"" version "\",\"said\":\"" said "\",\"ms\":" time ",\"findings\":[" findings "]}\n"
#define FOUND "{\"key\":\"" HASH "\",\"rule\":\"r\",\"file\":\"a.c\",\"function\":\"f\"}"
#define REPORT(success, truncated, results, strings) \
    "{\"success\":" success ",\"results\":{" results "},\"truncated\":" truncated ",\"strings\":{" strings "}}"
#define BUILT(name) "\"" name "\":{\"success\":\"SUCCESS\",\"errors\":[]}"
#define STOPPED(name, errors) "\"" name "\":{\"success\":\"FAIL\",\"errors\":[" errors "]}"

enum { MANY = 40, SOURCE_BYTES = 1 << 17, FILE_FUZZ_RED = 3, FILE_CHECKS = 7 };

typedef struct whole_row {
    const char *source;
    const char *wanted;
} whole_row;

static char source[SOURCE_BYTES];
static char kept[TESTROWS_KIT_WHOLE];

static void expect_rows(ctest_t *test, testrows_form form, const whole_row *rows, size_t count) {
    for (size_t turn = 0; turn < count; turn++) {
        core_str_t text = core_str_from_cstr(rows[turn].source);
        CHECK_EQ_STR(test, testrows_kit_rows(form, text, TESTROWS_KIT_WHOLE), rows[turn].wanted);
        CHECK_EQ_STR(test, testrows_kit_rows(form, text, 1), rows[turn].wanted);
    }
}

static const char *last_line(const char *rows) {
    size_t length = strlen(rows);
    while (length > 1u && rows[length - 2u] != '\n') {
        length--;
    }
    return length > 0u ? rows + length - 1u : rows;
}

static size_t count_of(const char *rows, const char *word) {
    size_t count = 0;
    for (const char *place = strstr(rows, word); place != NULL; place = strstr(place + 1, word)) {
        count++;
    }
    return count;
}

static void t_a_cut_file_is_not_a_pass(ctest_t *test) {
    static const size_t numbers[] = {0, 1, 2, 5, 6};
    for (size_t turn = 0; turn < sizeof numbers / sizeof numbers[0]; turn++) {
        testrows_kit_file file = testrows_kit_file_at(numbers[turn]);
        core_buf_t into;
        bool line_end = file.text.ptr[file.text.len - 1u] == '\n';
        size_t whole = file.text.len - (line_end ? 1u : 0u);
        CHECK(test, core_buf_init(&into, kept, sizeof kept));
        testrows_kit_put(&into, file.form, file.text, TESTROWS_KIT_WHOLE);
        for (size_t length = 0; length < whole; length++) {
            const char *rows = testrows_kit_rows(file.form, (core_str_t){file.text.ptr, length}, TESTROWS_KIT_WHOLE);
            CHECK(test, strncmp(last_line(rows), "end not_run ", sizeof "end not_run " - 1u) == 0);
        }
        CHECK_EQ_STR(test, testrows_kit_rows(file.form, (core_str_t){file.text.ptr, whole}, TESTROWS_KIT_WHOLE), core_buf_cstr(&into));
    }
}

static void t_a_cut_red_fuzz_run_is_never_a_pass(ctest_t *test) {
    core_str_t text = testrows_kit_file_at(FILE_FUZZ_RED).text;
    for (size_t length = 0; length <= text.len; length++) {
        const char *rows = testrows_kit_rows(TESTROWS_FUZZ, (core_str_t){text.ptr, length}, TESTROWS_KIT_WHOLE);
        bool red = strncmp(rows, "test fail ", sizeof "test fail " - 1u) == 0 || strncmp(rows, "test crash ", sizeof "test crash " - 1u) == 0;
        CHECK_EQ_U64(test, count_of(rows, "\n"), 1);
        CHECK(test, length < sizeof "fail " - 1u ? strncmp(rows, "end ", sizeof "end " - 1u) == 0 : red);
    }
}

static void t_a_cut_line_of_checks_is_not_a_pass(ctest_t *test) {
    core_str_t text = testrows_kit_file_at(FILE_CHECKS).text;
    size_t lines = 0;
    for (size_t length = 1; length < text.len; length++) {
        const char *rows = testrows_kit_rows(TESTROWS_CHECKS, (core_str_t){text.ptr, length}, TESTROWS_KIT_WHOLE);
        bool whole = text.ptr[length - 1u] == '\n' || text.ptr[length] == '\n';
        lines += text.ptr[length] == '\n' ? 1u : 0u;
        CHECK_EQ_U64(test, count_of(rows, "check "), lines);
        CHECK_EQ_U64(test, count_of(rows, "end not_run "), whole ? 0 : 1);
    }
}

static void t_errors_of_a_compiler_are_never_a_pass(ctest_t *test) {
    for (size_t number = FILE_CHECKS + 1; number < TESTROWS_KIT_FILES; number++) {
        core_str_t text = testrows_kit_file_at(number).text;
        for (size_t length = 0; length <= text.len; length++) {
            CHECK_EQ_U64(test, count_of(testrows_kit_rows(TESTROWS_COMPILER, (core_str_t){text.ptr, length}, TESTROWS_KIT_WHOLE), " pass "), 0);
        }
    }
    CHECK_EQ_STR(test, testrows_kit_rows(TESTROWS_COMPILER, core_str_from_cstr("2 errors generated.\n"), TESTROWS_KIT_WHOLE), "");
}

static void t_a_file_that_contradicts_itself(ctest_t *test) {
    static const whole_row rows[] = {
        {"", TESTROWS_KIT_EMPTY},
        {"\n \r\n", TESTROWS_KIT_EMPTY},
        {LAST("0", "0"), TESTROWS_KIT_NUMBERS},
        {LAST("1", "1"), TESTROWS_KIT_NUMBERS},
        {GOOD LAST("2", "2"), GOOD_ROW TESTROWS_KIT_NUMBERS},
        {GOOD LAST("2", "1"), GOOD_ROW TESTROWS_KIT_NUMBERS},
        {GOOD LAST("1", "0"), GOOD_ROW TESTROWS_KIT_NUMBERS},
        {GOOD LAST("1", "1.0"), GOOD_ROW TESTROWS_KIT_NUMBERS},
        {CASE("k/b", "fail", "x") LAST("1", "1"), "test fail " TARGET " k/b -:0:0 | x\n" TESTROWS_KIT_NUMBERS},
        {GOOD, GOOD_ROW TESTROWS_KIT_CUT},
        {GOOD LAST("1", "1") GOOD, GOOD_ROW GOOD_ROW TESTROWS_KIT_BEHIND},
        {GOOD LAST("1", "1") LAST("1", "1"), GOOD_ROW TESTROWS_KIT_BEHIND},
        {GOOD LAST("1", "1") "x", GOOD_ROW TESTROWS_KIT_BEHIND},
        {GOOD "{\"id\":\n" LAST("1", "1"), GOOD_ROW TESTROWS_KIT_BROKEN},
        {GOOD "{} {}\n" LAST("1", "1"), GOOD_ROW TESTROWS_KIT_BROKEN},
    };
    expect_rows(test, TESTROWS_TESTS, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_strange_test_is_no_test(ctest_t *test) {
    static const char *const rows[] = {
        CASE("k/a", "pass", "x"),
        CASE("k/a", "fail", ""),
        CASE("k/a", "PASS", ""),
        CASE("", "pass", ""),
        CASE(LETTERS_256 "a", "pass", ""),
        "{\"id\":\"k/a\",\"status\":\"fail\",\"status\":\"pass\",\"reason\":\"\"}\n",
        "{\"id\":\"k/a\",\"status\":\"pass\"}\n",
        "{\"id\":\"k/a\",\"status\":\"pass\",\"reason\":null}\n",
        "{\"id\":\"k/a\",\"status\":\"pass\",\"reason\":\"\",\"id\":[]}\n",
        "{\"id\":\"k/a\",\"status\":\"pass\",\"reason\":\"\",\"summary\":{\"total\":1}}\n",
        CASE("k/a", "fail", LETTERS_256 LETTERS_256 LETTERS_256 LETTERS_256 "a"),
    };
    for (size_t turn = 0; turn < sizeof rows / sizeof rows[0]; turn++) {
        core_buf_t into;
        CHECK(test, core_buf_init(&into, source, sizeof source));
        core_buf_put_str(&into, core_str_from_cstr(rows[turn]));
        core_buf_put_str(&into, core_str_from_cstr(LAST("1", "1")));
        CHECK_EQ_STR(test, testrows_kit_rows(TESTROWS_TESTS, core_buf_str(&into), TESTROWS_KIT_WHOLE), TESTROWS_KIT_BROKEN);
    }
}

static void t_a_whole_file_has_no_end_row(ctest_t *test) {
    static const whole_row rows[] = {
        {GOOD "{\"summary\":{\"total\":1,\"passed\":1}}", GOOD_ROW},
        {"{\"id\":\"k/a\",\"status\":\"pass\",\"reason\":\"\",\"more\":[{\"id\":1}]}\r\n\r\n{\"summary\":{\"total\":1,\"passed\":1}}\r\n", GOOD_ROW},
        {CASE(LETTERS_256, "pass", "") LAST("1", "1"), "test pass " TARGET " " LETTERS_256 " -:0:0 | -\n"},
    };
    expect_rows(test, TESTROWS_TESTS, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_fuzz_run_needs_both_files(ctest_t *test) {
    static const whole_row rows[] = {
        {"", TESTROWS_KIT_EMPTY},
        {"\n", TESTROWS_KIT_TWO_WORDS},
        {"pass\n", TESTROWS_KIT_TWO_WORDS},
        {"pass\nfuzz: x verdict: fail rc=1\n", TESTROWS_KIT_TWO_WORDS},
        {"pass\nother: x verdict: pass\n", TESTROWS_KIT_TWO_WORDS},
        {"passed\nfuzz: x verdict: passed\n", TESTROWS_KIT_TWO_WORDS},
        {"pass\nfuzz: x verdict: pass\nreproducer: crash-1 (\n", TESTROWS_KIT_TWO_WORDS},
        {"pass\nfuzz: x verdict: pass\n==PID==ERROR: AddressSanitizer: x\n    #0 0xADDR in f a.c:3:4\n", TESTROWS_KIT_TWO_WORDS},
        {"pass\nfuzz: x verdict: pass\na.c:3:4: runtime error: x\n", TESTROWS_KIT_TWO_WORDS},
        {"pass\nfuzz: x verdict: pass\nERROR: ", TESTROWS_KIT_TWO_WORDS},
        {"pass\nfuzz: x verdict: pass", "test pass " TARGET " - -:0:0 | -\n"},
        {"fail rc=1\nfuzz: x verdict: pass\n", "test fail " TARGET " - -:0:0 | fail rc=1\n"},
    };
    expect_rows(test, TESTROWS_FUZZ, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_red_fuzz_run_says_what_and_where(ctest_t *test) {
    static const whole_row rows[] = {
        {"fail rc=1\n\nreproducer: oom-1\nreproducer: timeout-2\n", "test crash " TARGET " oom-1 -:0:0 | fail rc=1\n"},
        {"fail rc=1\n\nreproducer: timeout-1 (x\n", "test timeout " TARGET " timeout-1 -:0:0 | fail rc=1\n"},
        {"fail rc=1\n\nreproducer: leak-1 (x\n", "test fail " TARGET " leak-1 -:0:0 | fail rc=1\n"},
        {"fail rc=1\n\nERROR: a\nb.c:1:2: runtime error: b\n #0 0x1 in one\n #1 0x1 in two b.c:3:4\n #2 0x1 in three c.c:5\n #3 0x1 in four\n",
         "test fail " TARGET " - b.c:3:4 | a/one/two b.c:3:4/three c.c:5\n"},
        {"fail rc=1\n\n #1 0x1 in one\nERROR: a\n#2 none\n", "test fail " TARGET " - -:0:0 | one\n"},
    };
    expect_rows(test, TESTROWS_FUZZ, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_report_that_says_two_things(ctest_t *test) {
    static const whole_row rows[] = {
        {REPORT("true", "false", BUILT("a"), ""), "target pass a - -:0:0 | -\n"},
        {REPORT("true", "true", BUILT("a"), ""), "target pass a - -:0:0 | -\n" TESTROWS_KIT_CUT},
        {REPORT("false", "false", BUILT("a"), ""), "target pass a - -:0:0 | -\n" TESTROWS_KIT_NUMBERS},
        {REPORT("true", "false", BUILT("a") "," STOPPED("b", ""), ""),
         "target pass a - -:0:0 | -\ntarget fail b - -:0:0 | -\n" TESTROWS_KIT_NUMBERS},
        {REPORT("true", "false", "", ""), TESTROWS_KIT_NUMBERS},
        {REPORT("false", "false", BUILT("a") ",\"b\":{\"errors\":[]}", ""), "target pass a - -:0:0 | -\ntarget fail b - -:0:0 | -\n"},
        {REPORT("false", "false", "\"a\":{\"success\":\"FAIL\",\"configured\":{\"p\":{\"success\":\"SUCCESS\"}}}", ""), "target fail a - -:0:0 | -\n"},
        {REPORT("null", "false", BUILT("a"), ""), "target pass a - -:0:0 | -\n" TESTROWS_KIT_CUT},
        {"{\"success\":true,\"results\":{" BUILT("a") "},\"truncated\":false}", "target pass a - -:0:0 | -\n" TESTROWS_KIT_CUT},
        {"{\"success\":true,\"results\":{" BUILT("a") "},\"strings\":{}}", "target pass a - -:0:0 | -\n" TESTROWS_KIT_CUT},
        {REPORT("true", "false", BUILT("a"), "") "}", "target pass a - -:0:0 | -\n" TESTROWS_KIT_CUT},
        {"", TESTROWS_KIT_EMPTY},
        {" \n", TESTROWS_KIT_EMPTY},
        {"hello", TESTROWS_KIT_CUT},
        {"\vhello", TESTROWS_KIT_CUT},
        {"[1]", TESTROWS_KIT_CUT},
    };
    expect_rows(test, TESTROWS_REPORT, rows, sizeof rows / sizeof rows[0]);
}

static void t_an_error_finds_its_text(ctest_t *test) {
    static const whole_row rows[] = {
        {REPORT("false", "false", STOPPED("errors", "{\"message_content\":\"1\"},{\"message_content\":\"2\"},{\"message_content\":\"1\"}"),
                "\"1\":\"\\n one }\\ntwo\",\"3\":\"no\",\"strings\":\"no\""),
         "target fail errors - -:0:0 | -\nerror fail errors - -:0:0 |  one }\nerror fail errors - -:0:0 | the report has no text for it\n"},
        {REPORT("false", "false", STOPPED("a", "{\"message_content\":\"1\",\"stderr_content\":\"2\",\"category\":\"c\"}"),
                "\"2\":\"said\\na.c:1:2: error: x\",\"1\":\"no\""),
         "target fail a - -:0:0 | -\nerror fail a c a.c:1:2 | x\n"},
        {REPORT("false", "false", STOPPED("a", "{\"message_content\":\"1\",\"stderr_content\":\"2\",\"category\":\"c\"}"),
                "\"2\":\"a.c:1:2: warning: x\\nerror: y\",\"1\":\"no\""),
         "target fail a - -:0:0 | -\nerror fail a c -:0:0 | error: y\n"},
        {REPORT("false", "false", STOPPED("a", "{\"message_content\":\"1\",\"stderr_content\":\"2\",\"category\":\"c\"}"), "\"1\":\"no\",\"2\":\"said\""),
         "target fail a - -:0:0 | -\nerror fail a c -:0:0 | said\n"},
        {REPORT("false", "false", STOPPED("a", "{\"message_content\":\"x\",\"category\":\"c\"}"), "\"x\":\"no\",\"y\":\"no\""),
         "target fail a - -:0:0 | -\nerror fail a c -:0:0 | the report has no text for it\n"},
        {REPORT("false", "false", STOPPED("a", "{\"owner\":\"b (p)\",\"category\":\"c\"},{\"owner\":\"a (p)\",\"category\":\"c\"}"), ""),
         "target fail a - -:0:0 | -\nerror fail b c -:0:0 | the report has no text for it\nerror fail a c -:0:0 | the report has no text for it\n"},
    };
    for (size_t turn = 0; turn < sizeof rows / sizeof rows[0]; turn++) {
        const char *got = testrows_kit_rows(TESTROWS_REPORT, core_str_from_cstr(rows[turn].source), 1);
        CHECK_EQ_U64(test, strcmp(got, rows[turn].wanted) == 0 ? turn : TESTROWS_KIT_WHOLE, turn);
    }
}

static void t_a_check_is_only_green_when_it_says_so(ctest_t *test) {
    static const whole_row rows[] = {
        {CHECKED(HASH, "green", "7", ""), "check pass " TARGET " c -:0:0 0123 7ms 0 findings 0 keys | -\n"},
        {CHECKED(HASH, "yellow", "7", ""), "check not_run " TARGET " c -:0:0 0123 7ms 0 findings 0 keys | it said an unknown word\n"},
        {CHECKED(HASH, "green", "7", FOUND), "check not_run " TARGET " c -:0:0 0123 7ms 1 findings 1 keys | it said green and has findings\n"},
        {CHECKED(HASH, "nothing", "7", FOUND), "check not_run " TARGET " c -:0:0 0123 7ms 1 findings 1 keys | it said nothing and has findings\n"},
        {CHECKED(HASH, "red", "7", ""), "check fail " TARGET " c -:0:0 0123 7ms 0 findings 0 keys | -\n"},
        {CHECKED(HASH, "red", "7", "{\"key\":\"" HASH "\",\"rule\":\"r\"}," FOUND), "check fail " TARGET " c -:0:0 0123 7ms 2 findings 2 keys | r\n"},
        {"{\"findings\":[" FOUND "],\"ms\":7,\"said\":\"red\",\"version\":\"" HASH "\",\"check\":\"c\"}",
         "check fail " TARGET " c a.c:0:0 0123 7ms 1 findings 1 keys | r in f\n"},
    };
    expect_rows(test, TESTROWS_CHECKS, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_strange_check_is_no_check(ctest_t *test) {
    static const whole_row rows[] = {
        {"", TESTROWS_KIT_EMPTY},
        {"\n\n", TESTROWS_KIT_EMPTY},
        {CHECKED("0123456789ABCDEF0123456789abcdef0123456789abcdef0123456789abcdef", "green", "7", ""), TESTROWS_KIT_BROKEN},
        {CHECKED("12", "green", "7", ""), TESTROWS_KIT_BROKEN},
        {CHECKED(HASH, "green", "1.5", ""), TESTROWS_KIT_BROKEN},
        {CHECKED(HASH, "green", "-1", ""), TESTROWS_KIT_BROKEN},
        {CHECKED(HASH, "red", "7", "{\"key\":\"12\"}"), TESTROWS_KIT_BROKEN},
        {CHECKED(HASH, "red", "7", FOUND ",{\"rule\":\"r\"}"), TESTROWS_KIT_BROKEN},
        {"{\"check\":\"c\",\"version\":\"" HASH "\",\"ms\":7}\n", TESTROWS_KIT_BROKEN},
        {"{\"check\":\"c\",\"version\":\"" HASH "\",\"said\":\"red\",\"said\":\"green\",\"ms\":7}\n", TESTROWS_KIT_BROKEN},
        {CHECKED(HASH, "green", "7", "") "{\"check\":\"c\",\"vers", "check pass " TARGET " c -:0:0 0123 7ms 0 findings 0 keys | -\n" TESTROWS_KIT_BROKEN},
    };
    expect_rows(test, TESTROWS_CHECKS, rows, sizeof rows / sizeof rows[0]);
}

static void t_more_findings_than_keys(ctest_t *test) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, source, sizeof source));
    core_buf_put_str(&into, core_str_from_cstr("{\"check\":\"c\",\"version\":\"" HASH "\",\"said\":\"red\",\"ms\":7,\"findings\":[" FOUND));
    for (size_t turn = 1; turn < MANY; turn++) {
        core_buf_put_str(&into, core_str_from_cstr("," FOUND));
    }
    core_buf_put_str(&into, core_str_from_cstr("]}\n"));
    CHECK_EQ_STR(test, testrows_kit_rows(TESTROWS_CHECKS, core_buf_str(&into), TESTROWS_KIT_WHOLE),
                 "check fail " TARGET " c a.c:0:0 0123 7ms 40 findings 32 keys | r in f\n");
}

static void put_numbered(core_buf_t *into, const char *before, size_t number, const char *after) {
    core_buf_put_str(into, core_str_from_cstr(before));
    core_buf_put_u64(into, number);
    core_buf_put_str(into, core_str_from_cstr(after));
}

static void t_more_errors_than_room(ctest_t *test) {
    core_buf_t into;
    const char *rows;
    CHECK(test, core_buf_init(&into, source, sizeof source));
    core_buf_put_str(&into, core_str_from_cstr("{\"success\":false,\"truncated\":false,\"results\":{"));
    for (size_t turn = 0; turn < MANY; turn++) {
        put_numbered(&into, turn == 0u ? "\"t" : ",\"t", turn, "\":{\"success\":\"FAIL\",\"errors\":[{\"message_content\":\"");
        put_numbered(&into, "", turn, "\"}]}");
    }
    core_buf_put_str(&into, core_str_from_cstr("},\"strings\":{"));
    for (size_t turn = 0; turn < MANY; turn++) {
        put_numbered(&into, turn == 0u ? "\"" : ",\"", turn, "\":\"");
        put_numbered(&into, "m", turn, "\"");
    }
    core_buf_put_str(&into, core_str_from_cstr("}}"));
    rows = testrows_kit_rows(TESTROWS_REPORT, core_buf_str(&into), TESTROWS_KIT_WHOLE);
    CHECK_EQ_U64(test, count_of(rows, "target fail "), MANY);
    CHECK_EQ_U64(test, count_of(rows, "error fail "), TESTROWS_ERRORS);
    CHECK_EQ_STR(test, last_line(rows), "error fail t31 - -:0:0 | m31\n");
    CHECK_EQ_U64(test, testrows_kit_left(), MANY - TESTROWS_ERRORS);
}

static void t_a_text_above_the_room_is_no_text(ctest_t *test) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, source, sizeof source));
    core_buf_put_str(&into, core_str_from_cstr("{\"success\":false,\"truncated\":false,\"results\":{"));
    core_buf_put_str(&into, core_str_from_cstr(STOPPED("a", "{\"message_content\":\"1\"}") "},\"strings\":{\"1\":\""));
    for (size_t turn = 0; turn <= TESTROWS_ROOM; turn++) {
        core_buf_put_char(&into, 'x');
    }
    core_buf_put_str(&into, core_str_from_cstr("\"}}"));
    CHECK_EQ_STR(test, testrows_kit_rows(TESTROWS_REPORT, core_buf_str(&into), TESTROWS_KIT_WHOLE),
                 "target fail a - -:0:0 | -\nerror fail a - -:0:0 | the report has no text for it\n");
}

CTEST_SUITE("testrows_whole", {"a_cut_file_is_not_a_pass", t_a_cut_file_is_not_a_pass},
            {"a_cut_red_fuzz_run_is_never_a_pass", t_a_cut_red_fuzz_run_is_never_a_pass},
            {"a_cut_line_of_checks_is_not_a_pass", t_a_cut_line_of_checks_is_not_a_pass},
            {"errors_of_a_compiler_are_never_a_pass", t_errors_of_a_compiler_are_never_a_pass},
            {"a_file_that_contradicts_itself", t_a_file_that_contradicts_itself},
            {"a_strange_test_is_no_test", t_a_strange_test_is_no_test},
            {"a_whole_file_has_no_end_row", t_a_whole_file_has_no_end_row},
            {"a_fuzz_run_needs_both_files", t_a_fuzz_run_needs_both_files},
            {"a_red_fuzz_run_says_what_and_where", t_a_red_fuzz_run_says_what_and_where},
            {"a_report_that_says_two_things", t_a_report_that_says_two_things},
            {"an_error_finds_its_text", t_an_error_finds_its_text},
            {"a_check_is_only_green_when_it_says_so", t_a_check_is_only_green_when_it_says_so},
            {"a_strange_check_is_no_check", t_a_strange_check_is_no_check},
            {"more_findings_than_keys", t_more_findings_than_keys},
            {"more_errors_than_room", t_more_errors_than_room},
            {"a_text_above_the_room_is_no_text", t_a_text_above_the_room_is_no_text})
