#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/buckread/tests/buckread_kit.h"

typedef struct refusal_row {
    const char *text;
    const char *shown;
} refusal_row;

static void expect_all(ctest_t *test, const refusal_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, buckread_kit_show(rows[index].text), rows[index].shown);
    }
}

static void t_an_if_is_refused_with_its_line(ctest_t *test) {
    static const refusal_row rows[] = {
        {"if True:\n    c_test(name = \"x\")\n", "not ours 2 if"},
        {"\nfor name in [\"a\"]:\n", "not ours 3 for"},
        {"def rule(name):\n", "not ours 2 def"},
        {"if\n", "not ours 2 if"},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_other_words_are_refused(ctest_t *test) {
    static const refusal_row rows[] = {
        {"c_test(name = \"x\", deps = select({}))\n", "not ours 2 select"},
        {"c_test(name = \"x\", srcs = [x for x in y])\n", "not ours 2 x"},
        {"c_test(name = \"x\", srcs = [\"a\" for x in y])\n", "not ours 2 for"},
        {"c_test(name = \"x\" if y else \"z\")\n", "not ours 2 if"},
        {"c_test(name = \"x\", srcs = _NONE)\n", "not ours 2 _NONE"},
        {"c_test(name = \"x\", srcs =\n    _NONE)\n", "not ours 3 _NONE"},
        {"_A = _A\n", "not ours 2 _A"},
        {"glob = [\"a\"]\n", "not ours 2 glob"},
        {"True = [\"a\"]\n", "not ours 2 True"},
        {"False = [\"a\"]\n", "not ours 2 False"},
        {"c_test = [\"a\"]\n", "not ours 2 ="},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_only_the_known_file_is_loaded(ctest_t *test) {
    static const refusal_row rows[] = {
        {"load(\"//lib:other.bzl\", \"c_test\")\n", "not ours 2 //lib:other.bzl"},
        {"load(\n    \"other.bzl\")\n", "not ours 3 other.bzl"},
        {"load(\"@gate//rules:c.bzl\", \"c_wasm\")\n", "not ours 2 c_wasm"},
        {"load(\"@gate//rules:c.bzl\",\n    \"c_wasm\")\n", "not ours 3 c_wasm"},
        {"load(\"@gate//rules:c.bzl\", test = \"c_test\")\n", "not ours 2 test"},
        {"load()\n", "not ours 2 )"},
        {"c_fuzz(name = \"x\")\n", "not ours 2 c_fuzz"},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_strings_are_plain(ctest_t *test) {
    static const refusal_row rows[] = {
        {"\"\"\"text\"\"\"\n", "not ours 2 \""},
        {"c_test(name = 'x')\n", "not ours 2 '"},
        {"c_test(name = \"x\\n\")\n", "not ours 2 \""},
        {"c_test(name = \"x\n\")\n", "not ours 2 \""},
        {"c_test(name = \"x", "not ours 2 \""},
        {"c_test(name = \"\"\"x\"\"\")\n", "not ours 2 \""},
        {"c_test(\"x\")\n", "not ours 2 \""},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_the_form_is_exact(ctest_t *test) {
    static const refusal_row rows[] = {
        {"c_test(name = \"x\"", "not ours 2 "},
        {"c_test(name = \"x\"))\n", "not ours 2 )"},
        {"c_test(name = \"x\") c_test(name = \"x\")\n", "not ours 2 c_test"},
        {" c_test(name = \"x\")\n", "not ours 2 c_test"},
        {"\tc_test(name = \"x\")\n", "not ours 2 \t"},
        {"c_test(name = \"x\", , srcs = [])\n", "not ours 2 ,"},
        {"c_test(name = \"x\", srcs = [,])\n", "not ours 2 ,"},
        {"c_test(name = \"x\" srcs = [])\n", "not ours 2 srcs"},
        {"c_test(name = \"x\", **more)\n", "not ours 2 *"},
        {"c_test(name = \"x\")\r\n", "not ours 2 \r"},
        {"c_test\n(name = \"x\")\n", "not ours 2 \n"},
        {"1_a = [\"a\"]\n", "not ours 2 1_a"},
        {"c_test(name = \"x\", 1 = 2)\n", "not ours 2 1"},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_list_ends_with_its_line(ctest_t *test) {
    static const refusal_row rows[] = {
        {"_A = [\"a\"]\n    + [\"b\"]\n", "not ours 3 +"},
        {"_A += [\"a\"]\n", "not ours 2 _A"},
        {"_A = \"text\"\n", "not ours 2 \""},
        {"c_test(name = \"x\", srcs = \"a.c\")\n", "not ours 2 \""},
        {"c_test(name = \"x\",\n    deps =\n    True)\n", "not ours 4 True"},
        {"c_test(name = \"x\", headers = 7)\n", "not ours 2 7"},
        {"c_test(name = \"x\", exported_deps = \":a\")\n", "not ours 2 \""},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_numbers_are_whole(ctest_t *test) {
    static const refusal_row rows[] = {
        {"c_test(name = \"x\", size = 010)\n", "not ours 2 010"},
        {"c_test(name = \"x\", size = 1x)\n", "not ours 2 1x"},
        {"c_test(name = \"x\", size = -1)\n", "not ours 2 -"},
        {"c_test(name = \"x\", size = 18446744073709551616)\n", "not ours 2 18446744073709551616"},
        {"c_test(name = \"x\", size = 18446744073709551615)\n", "2 c_test x: name = \"x\"; size = 18446744073709551615\n"},
        {"c_test(name = \"x\", size = 0)\n", "2 c_test x: name = \"x\"; size = 0\n"},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_glob_has_one_form(ctest_t *test) {
    static const refusal_row rows[] = {
        {"c_test(name = \"x\", srcs = glob())\n", "not ours 2 )"},
        {"c_test(name = \"x\", srcs = glob(\"a\"))\n", "not ours 2 \""},
        {"c_test(name = \"x\", srcs = glob([\"a\"],\n    skip = [\"b\"]))\n", "not ours 3 skip"},
        {"c_test(name = \"x\", srcs = glob([\"a\"], exclude = [\"b\"], more = []))\n", "not ours 2 more"},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_twice_is_refused(ctest_t *test) {
    static const refusal_row rows[] = {
        {"c_test(name = \"x\")\nc_library(name = \"x\")\n", "twice 3 x"},
        {"c_test(name = \"x\", srcs = [], srcs = [])\n", "twice 2 srcs"},
        {"c_test(name = \"x\", size = 1,\n    size = 1)\n", "twice 3 size"},
        {"_A = []\n_A = []\n", "twice 3 _A"},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_target_has_a_name(ctest_t *test) {
    static const refusal_row rows[] = {
        {"c_test()\n", "no name 2 c_test"},
        {"c_test(srcs = [])\n", "no name 2 c_test"},
        {"c_test(\n    name = [\"x\"])\n", "no name 2 c_test"},
        {"c_test(name = [])\n", "no name 2 c_test"},
        {"c_test(name = \"\")\n", "no name 2 c_test"},
        {"c_test(name = 7)\n", "no name 2 c_test"},
    };
    expect_all(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_whole_or_not_at_all(ctest_t *test) {
    const char *text = "load(\"@gate//rules:c.bzl\", \"c_test\")\nc_test(name = \"x\")\nif x:\n";
    buckread_answer answer = buckread_kit_read(core_str_from_cstr(text), core_str_from_cstr("lib/a"));
    CHECK_EQ_U64(test, answer.code, BUCKREAD_NOT_OURS);
    CHECK_EQ_U64(test, answer.line, 3);
    CHECK_EQ_MEM(test, answer.word.ptr, answer.word.len, "if", 2);
    CHECK_EQ_U64(test, answer.targets, 0);
    CHECK_EQ_U64(test, answer.arguments, 0);
    CHECK_EQ_U64(test, answer.items, 0);
}

CTEST_SUITE("buckread_refusal", {"an_if_is_refused_with_its_line", t_an_if_is_refused_with_its_line},
            {"other_words_are_refused", t_other_words_are_refused}, {"only_the_known_file_is_loaded", t_only_the_known_file_is_loaded},
            {"strings_are_plain", t_strings_are_plain}, {"the_form_is_exact", t_the_form_is_exact},
            {"a_list_ends_with_its_line", t_a_list_ends_with_its_line}, {"numbers_are_whole", t_numbers_are_whole},
            {"a_glob_has_one_form", t_a_glob_has_one_form}, {"twice_is_refused", t_twice_is_refused},
            {"a_target_has_a_name", t_a_target_has_a_name}, {"whole_or_not_at_all", t_whole_or_not_at_all})
