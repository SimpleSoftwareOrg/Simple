#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shwrite/tests/shwrite_kit.h"

static char g_long[SHWRITE_OLD + 4];

static void t_a_replace_that_fits_twice_is_refused_with_both_lines(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("replace|lib/one.c|int one;|x", "");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_STR(test, state->said.text,
                 "replace: lib/one.c: the old text stands 2 times, at lines 1 and 3; give more text around it, or --all\n");
}

static void check_replace_ok(ctest_t *test, const char *words, const char *expected) {
    const shwrite_kit_state *state = shwrite_kit_ask(words, "");
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, SHWRITE_DONE);
    CHECK_EQ_STR(test, state->said.text, expected);
}

static void check_replace_has(ctest_t *test, const char *words, const char *input, const char *part) {
    const shwrite_kit_state *state = shwrite_kit_ask(words, input);
    CHECK(test, state->sound);
    CHECK_EQ_U64(test, state->answer, SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, part) != NULL);
}

static void t_all_places_with_all(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    check_replace_ok(test, "replace|--all|lib/one.c|int one;|x", "replace: lib/one.c: 2 places\n");
    check_replace_ok(test, "replace|lib/one.c|--all|int one;|x", "replace: lib/one.c: 2 places\n");
    CHECK(test, shwrite_kit_set("five", TREEROWS_PLAIN, "aaaaa\n"));
    check_replace_ok(test, "replace|--all|five|aa|b", "replace: five: 2 places\n");
    CHECK(test, core_str_eq(shwrite_kit_find("five")->content, core_str_from_cstr("bba\n")));
    CHECK(test, shwrite_kit_set("three", TREEROWS_PLAIN, "aaa\n"));
    check_replace_has(test, "replace|three|aa|b", "", "2 times, at lines 1 and 1");
}

static void t_the_nearest_line_is_named(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    check_replace_has(test, "replace|lib/one.c", "=== OLD\nint two = 2;\n=== NEW\nx\n", "line 2 is alike: int  two = 2;");
    check_replace_has(test, "replace|lib/one.c|zebra|x", "", "no line is alike");
    CHECK(test, shwrite_kit_set("seq", TREEROWS_PLAIN, "a\nb\nc\na\nb\nd\ne\n"));
    check_replace_has(test, "replace|seq|a\nb\nd\nf\n|x", "", "from line 4 on 3 lines are the same, then line 7 has: e");
    CHECK(test, shwrite_kit_set("short", TREEROWS_PLAIN, "a\nb\n"));
    check_replace_has(test, "replace|short|b\nc\n|x", "", "from line 2 on 1 line is the same, then the file ends");
}

static void t_an_old_text_over_two_lines(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    const shwrite_kit_state *state = shwrite_kit_ask("replace|lib/one.c|2;\nint one;|3;", "");
    CHECK(test, state->sound && state->answer == SHWRITE_DONE);
    CHECK(test, core_str_eq(shwrite_kit_find("lib/one.c")->content, core_str_from_cstr("int one;\n  int  two = 3;\nint three;\n")));
    CHECK_EQ_STR(test, state->said.text, "replace: lib/one.c: 1 place, line 2\n");
}

static void check_replace_refused(ctest_t *test, const char *words, const char *expected) {
    const shwrite_kit_state *state = shwrite_kit_ask(words, "");
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK_EQ_U64(test, state->said.exit_code, 1);
    CHECK_EQ_STR(test, state->said.text, expected);
}

static void t_what_makes_no_sense_is_refused(ctest_t *test) {
    static const char *const words[] = {
        "replace|a.txt||x", "replace|a.txt|one|one", "replace|missing|a|b",
        "replace|lib|a|b", "replace|way|a|b", "replace|a.txt|only",
    };
    static char big_input[SHWRITE_OLD + 32];
    CHECK(test, shwrite_kit_usual());
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        CHECK_EQ_U64(test, shwrite_kit_ask(words[index], "")->answer, SHWRITE_REFUSED);
    }
    CHECK_EQ_U64(test, shwrite_kit_ask("replace|a.txt", "=== NEW\nx\n=== OLD\ny\n")->answer, SHWRITE_REFUSED);
    memset(g_long, 'a', SHWRITE_OLD + 1u);
    memcpy(big_input, "=== OLD\n", 8);
    memcpy(big_input + 8, g_long, SHWRITE_OLD + 1u);
    memcpy(big_input + 9 + SHWRITE_OLD, "\n=== NEW\nb\n", 11);
    check_replace_has(test, "replace|a.txt", big_input, "65,536");
    CHECK_EQ_U64(test, shwrite_kit_ask_str("replace|a.txt|a|b", (core_str_t){NULL, 0})->answer, SHWRITE_REFUSED);
    shwrite_kit_hide_contents();
    check_replace_refused(test, "replace|a.txt|one|two",
                          "replace: a.txt: the content of this file is not here; give the whole file with write\n");
}

static void t_an_old_text_that_begins_with_a_minus(ctest_t *test) {
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("list.md", TREEROWS_EXECUTABLE, "- one\n- two\n"));
    check_replace_refused(test, "replace|list.md|- one|- 1",
                          "replace: \"- one\" is no option; put -- in front of a text that begins with -\n");
    check_replace_refused(test, "replace|list.md|- one\n- two\n|- 1\n",
                          "replace: \"- one\" is no option; put -- in front of a text that begins with -\n");
    check_replace_refused(test, "replace|list.md|-xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\xD0\xB6y|z",
                          "replace: \"-xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\" is no option; "
                          "put -- in front of a text that begins with -\n");
    check_replace_ok(test, "replace|list.md|--|- one|- 1", "replace: list.md: 1 place, line 1\n");
    CHECK(test, core_str_eq(shwrite_kit_find("list.md")->content, core_str_from_cstr("- 1\n- two\n")));
    CHECK_EQ_U64(test, shwrite_kit_find("list.md")->mode, TREEROWS_EXECUTABLE);
}

static void t_a_long_shown_line_is_cut_at_a_sign(ctest_t *test) {
    char file_buf[64];
    char input[128];
    memset(file_buf, 'x', 59);
    memcpy(file_buf + 59, "\xD0\xB6y", 4);
    memcpy(input, "=== OLD\n", 8);
    memset(input + 8, 'x', 59);
    memcpy(input + 67, "z\n=== NEW\nq\n", 13);
    CHECK(test, shwrite_kit_usual());
    CHECK(test, shwrite_kit_set("utf", TREEROWS_PLAIN, file_buf));
    CHECK(test, shwrite_kit_ask("replace|utf", "")->answer == SHWRITE_REFUSED);
    const shwrite_kit_state *state = shwrite_kit_ask("replace|utf", input);
    CHECK(test, state->sound && state->answer == SHWRITE_REFUSED);
    CHECK(test, strstr(state->said.text, "is alike: xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\n") != NULL);
}

CTEST_SUITE("shwrite_replace",
            {"a_replace_that_fits_twice_is_refused_with_both_lines", t_a_replace_that_fits_twice_is_refused_with_both_lines},
            {"all_places_with_all", t_all_places_with_all},
            {"the_nearest_line_is_named", t_the_nearest_line_is_named},
            {"an_old_text_over_two_lines", t_an_old_text_over_two_lines},
            {"an_old_text_that_begins_with_a_minus", t_an_old_text_that_begins_with_a_minus},
            {"what_makes_no_sense_is_refused", t_what_makes_no_sense_is_refused},
            {"a_long_shown_line_is_cut_at_a_sign", t_a_long_shown_line_is_cut_at_a_sign})
