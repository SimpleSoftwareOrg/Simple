#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shfind/tests/shfind_kit.h"

enum { LONG_LINE = 3000000, FIRST_BYTES = 65536, LONG_PATTERN = 5000, MANY_GLOBS = SHFIND_GLOBS + 1 };

static shfind_kit_said g_said;
static char g_long[LONG_LINE];

static void refuses(ctest_t *test, const char *const *lines, size_t count) {
    for (size_t index = 0; index < count; index++) {
        shfind_kit_tree(lines[index], &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHFIND_NOT_OURS ? lines[index] : "answered", lines[index]);
    }
}

static void answers(ctest_t *test, const char *words, shfind_answer answer) {
    shfind_kit_tree(words, &g_said);
    CHECK_EQ_STR(test, g_said.answer == answer ? words : "another answer", words);
}

static const char *const g_options[] = {"grep~-P~count~main.c", "grep~-G~count~main.c", "grep~-z~count~main.c", "grep~-b~count~main.c",
    "grep~-a~count~main.c", "grep~-I~count~main.c", "grep~-y~count~main.c", "grep~-f~main.c~main.c", "grep~-3~count~main.c", "grep~-nP~count~main.c",
    "grep~--color~count~main.c", "grep~--ignore-case~count~main.c", "grep~--include~*.c", "grep~--files~main.c", "grep~-?~count",
    "grep~-g~*.c~count~main.c", "grep~-V", "rg~-U~count~main.c", "rg~-nU~count", "rg~-v~count", "rg~-o~count", "rg~-m~1~count", "rg~-s~count",
    "rg~-S~count", "rg~-u~count", "rg~-L~count", "rg~-r~x~count", "rg~-f~main.c", "rg~-P~count", "rg~--hidden~count", "rg~--include=*.c~count",
    "rg~--files=1", "rg~--sort~path~count", "rg~-T~c~count", "rg~-H~count", "rg~-?", "rg~--help=1", "rg~-g=*.c~count", "rg~-A=1~count",
    "rg~-~~--no-such"};

static void t_an_unknown_option_is_not_ignored(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    refuses(test, g_options, sizeof g_options / sizeof g_options[0]);
}

static const char *const g_forms[] = {"grep", "rg", "", "egrep~count~main.c", "/bin/grep~count~main.c", "grep~-n", "rg~-n", "grep~-e", "grep~-A",
    "grep~-A~x~count~main.c", "grep~-A~-1~count~main.c", "grep~-A1x~count~main.c", "grep~-m~1k~count~main.c",
    "grep~-m~9999999999999999999~count~main.c", "grep~-E~-F~count~main.c", "grep~-FE~count~main.c", "rg~-t~rust~count", "rg~-t~~count",
    "grep~-r~count~lib//", "rg~count~lib//", "grep~count~-~-", "rg~count~-~-", "grep~count~/etc/passwd", "grep~count~/tree2/main.c", "rg~count~..",
    "grep~-r~count~../x", "grep~-l~-m1~count~bytes", "rg~-c~count~bytes", "rg~-w~count~bytes", "grep~-q~-m2~count~main.c", "grep~-ovx~count~main.c"};

static void t_a_form_we_do_not_know_is_not_guessed(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    refuses(test, g_forms, sizeof g_forms / sizeof g_forms[0]);
}

static const char *const g_unclear[] = {"grep~\\d~main.c", "grep~\\(a\\)\\1~main.c", "grep~\\(a~main.c", "grep~a\\)~main.c", "grep~-E~(a~main.c",
    "grep~-E~a)~main.c", "grep~-E~*a~main.c", "grep~-E~a|+b~main.c", "grep~-E~(?:a)~main.c", "grep~[a~main.c", "grep~[:space:]~main.c",
    "grep~a\\{2~main.c", "grep~-i~\303\274~main.c", "grep~\303~main.c", "rg~a{", "rg~{", "rg~a{,2}", "rg~a+?t", "rg~a??", "rg~a{1,2}?", "rg~*a",
    "rg~^*a", "rg~\\b*a", "rg~a)", "rg~(a", "rg~(?i)a", "rg~[\\w.]", "rg~[a[b]]", "rg~[a&&b]", "rg~[a--b]", "rg~[a~~b]", "rg~a\nb", "rg~-e~a\nb",
    "rg~-F~a\nb", "rg~\\pL", "rg~a\\", "rg~[z-a]"};

static void t_a_pattern_that_is_unclear_is_not_ours(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    refuses(test, g_unclear, sizeof g_unclear / sizeof g_unclear[0]);
}

static const char *const g_clear[] = {"grep~*a~main.c", "grep~a{~main.c", "grep~-E~a{~main.c", "grep~-E~a{2b~main.c", "grep~a\nb~main.c",
    "grep~(~main.c", "grep~[\\]~main.c", "grep~-F~\\d~main.c", "grep~-F~a)~main.c", "grep~-e~a~-e~~main.c", "rg~\\d~lib", "rg~a}~lib", "rg~]~lib",
    "rg~[]a]~lib", "rg~[^]a]x~lib", "rg~a{2}~lib", "rg~a{2,}~lib", "rg~a**~lib", "rg~()~lib", "rg~(|a)b~lib", "rg~-F~a{~lib", "rg~-F~(?~lib",
    "rg~[a-]~lib", "rg~\\(\\)\\[\\{~lib", "rg~[[:space:]]int~lib"};

static void t_strange_patterns_that_are_clear_are_answered(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    for (size_t index = 0; index < sizeof g_clear / sizeof g_clear[0]; index++) answers(test, g_clear[index], SHFIND_DONE);
}

static const char *const g_globs[] = {"grep~-r~--include=~a", "grep~-r~--include=[a~a", "grep~-r~--include=a\\~a", "grep~-r~--include=[a-Z]~a",
    "grep~-r~--include=[z-a]~a", "grep~-r~--include=[a-c-e]~a", "grep~-r~--include=[[:alpha:]]~a", "grep~-r~--include=[\\a]~a",
    "grep~-r~--include=[a/b]~a", "rg~-g~~a", "rg~-g~!~a", "rg~-g~/~a", "rg~-g~a//~a", "rg~-g~//a~a", "rg~-g~a**~a", "rg~-g~**a~a", "rg~-g~{a,b~a",
    "rg~-g~a}~a", "rg~-g~{a,{b,c}}~a", "rg~-g~{a,b}{c,d}~a", "rg~-g~{a/b,c}~a", "rg~-g~{a,\\b}~a", "rg~-g~a ~a", "rg~-g~}a{~a",
    "rg~-g~a{}~a", "rg~-g~a{,,}~a", "rg~-g~{a[,],b}~a", "rg~-g~a[{]b~a", "rg~-g~a[}]b~a"};

static void t_a_glob_that_is_unclear_is_not_ours(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    refuses(test, g_globs, sizeof g_globs / sizeof g_globs[0]);
}

static void t_signs_beyond_ascii_are_refused_where_they_matter(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    answers(test, "grep~-w~gr~odd/signs", SHFIND_DONE);
    answers(test, "grep~\\w\\w~odd/signs", SHFIND_NOT_OURS);
    answers(test, "rg~5\\b~odd/signs", SHFIND_DONE);
    answers(test, "grep~\\w5~odd/signs", SHFIND_NOT_OURS);
    answers(test, "grep~[[:alpha:]]5~odd/signs", SHFIND_NOT_OURS);
    answers(test, "grep~-w~plain~odd/signs", SHFIND_DONE);
    answers(test, "grep~.5~odd/signs", SHFIND_DONE);
    answers(test, "grep~l.*n~odd/latin", SHFIND_NOT_OURS);
    answers(test, "rg~l.*n~odd/latin", SHFIND_NOT_OURS);
    answers(test, "grep~p.*n~odd/latin", SHFIND_DONE);
    answers(test, "grep~-A1~latin~odd/latin", SHFIND_NOT_OURS);
    answers(test, "rg~-A1~latin~odd/latin", SHFIND_DONE);
    answers(test, "grep~-w~x*~main.c", SHFIND_NOT_OURS);
}

static void t_the_signs_on_which_all_agree(ctest_t *test) {
    static const shfind_kit_row rows[] = {{"grep~a\\s*b", "a\302\240b"}, {"rg~a\\s*b", "a\343\200\200b"}, {"rg~a\\d*b", "a\331\243b"},
        {"rg~a\\w*b", "a\342\200\224b"}, {"grep~a[[:alpha:]]*b", "a\303\274b"}, {"grep~a\\w*b", "a\303b"}, {"grep~a.*b", "a\303b"},
        {"grep~a[^x]*b", "a\303b"}, {"grep~a\\S*b", "a\303b"}, {"grep~\\bab", "\303\227ab"}, {"grep~ab\\b", "ab\342\200\224"},
        {"grep~-iw~AB", "ab-ab\342\200\224"}, {"grep~\\bone two\\b", "one two\302\273"}, {"grep~-w~ab", "ab\303"}};
    static const shfind_kit_row agreed[] = {{"grep~a\\s*b", "a\303\274ab"}, {"rg~a\\s*b", "a\342\200\224ab"}, {"rg~a\\d*b", "a\342\200\224ab"},
        {"rg~a\\w*b", "a\303\274b"}, {"rg~a[[:alpha:]]*b", "a\303\274ab"}, {"grep~a[[:digit:]]*b", "a\303\274ab"}, {"grep~a[x]*b$", "\303ab"},
        {"grep~\\bab", "\342\200\224 ab"}, {"grep~ab\\b", "ab \342\200\224"}, {"grep~-iw~AB", "ab-ab \342\200\224"},
        {"grep~a.*b", "a\342\200\224b"}, {"grep~\\bab~-v", "\303\274ab"}, {"grep~-vw~ab", "ab\303\237"}, {"rg~a\\d*b", "\303ab"}};
    CHECK(test, shfind_kit_open());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        shfind_kit_pipe(rows[index].words, core_str_from_cstr(rows[index].output), &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHFIND_NOT_OURS ? rows[index].words : "answered", rows[index].words);
    }
    for (size_t index = 0; index < sizeof agreed / sizeof agreed[0]; index++) {
        shfind_kit_pipe(agreed[index].words, core_str_from_cstr(agreed[index].output), &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHFIND_DONE && g_said.exit_code == 0 ? agreed[index].words : "refused", agreed[index].words);
    }
}

static void t_a_file_with_a_mark_is_not_ours_for_rg(ctest_t *test) {
    static const char *const marks[] = {"\357\273\277count\n", "\376\377count\n", "\377\376count\n"};
    for (size_t index = 0; index < sizeof marks / sizeof marks[0]; index++) {
        CHECK(test, shfind_kit_open());
        CHECK(test, shfind_kit_set("marked", TREEROWS_PLAIN, core_str_from_cstr(marks[index])));
        answers(test, "rg~count", SHFIND_NOT_OURS);
        answers(test, "rg~count~lib", SHFIND_DONE);
        answers(test, "grep~-c~count~marked", SHFIND_DONE);
    }
}

static void t_a_late_zero_byte_is_not_ours(ctest_t *test) {
    static char text[FIRST_BYTES + 1];
    memset(text, 'a', sizeof text);
    text[FIRST_BYTES - 1] = '\0';
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("late", TREEROWS_PLAIN, (core_str_t){text, sizeof text}));
    answers(test, "grep~a~late", SHFIND_DONE);
    CHECK_EQ_STR(test, g_said.errors, "grep: late: binary file matches\n");
    text[FIRST_BYTES - 1] = 'a';
    text[FIRST_BYTES] = '\0';
    answers(test, "grep~a~late", SHFIND_NOT_OURS);
}

static void t_an_ignore_file_is_not_ours_for_rg(ctest_t *test) {
    static const char *const names[] = {".ignore", ".rgignore"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, shfind_kit_open());
        CHECK(test, shfind_kit_set(names[index], TREEROWS_PLAIN, core_str_from_cstr("lib\n")));
        answers(test, "rg~count", SHFIND_NOT_OURS);
        answers(test, "rg~count~lib/deep", SHFIND_NOT_OURS);
        answers(test, "rg~count~main.c", SHFIND_DONE);
        answers(test, "grep~-r~count", SHFIND_DONE);
    }
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("lib/deep/.ignore", TREEROWS_PLAIN, core_str_from_cstr("er\n")));
    answers(test, "rg~count~lib", SHFIND_NOT_OURS);
    answers(test, "rg~count~lib-a", SHFIND_DONE);
}

static void t_a_link_in_a_circle_is_not_ours(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("lib/up", TREEROWS_LINK, core_str_from_cstr("..")));
    answers(test, "grep~-R~count~lib", SHFIND_NOT_OURS);
    CHECK(test, strstr(g_said.output, "lib/one.c:") != NULL);
    CHECK(test, strstr(g_said.output, "lib/up/") == NULL);
    answers(test, "grep~-r~count~lib", SHFIND_DONE);
}

static void t_two_links_in_a_circle_are_seen_at_once(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("bin/to", TREEROWS_LINK, core_str_from_cstr("../lib-a")));
    CHECK(test, shfind_kit_set("lib-a/to", TREEROWS_LINK, core_str_from_cstr("../bin")));
    answers(test, "grep~-R~count~bin", SHFIND_NOT_OURS);
    CHECK_EQ_STR(test, g_said.output, "bin/run.sh:echo count\nbin/to/one.c:int count;\n");
}

static void t_a_link_to_itself_or_out_is_not_ours(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("bin/self", TREEROWS_LINK, core_str_from_cstr("self")));
    answers(test, "grep~-R~count~bin", SHFIND_NOT_OURS);
    answers(test, "grep~count~bin/self", SHFIND_NOT_OURS);
    CHECK(test, shfind_kit_open());
    CHECK(test, shfind_kit_set("bin/out", TREEROWS_LINK, core_str_from_cstr("/etc")));
    answers(test, "grep~-R~count~bin", SHFIND_NOT_OURS);
}

static void t_links_to_folders_have_a_limit(ctest_t *test) {
    static const char *const names[] = {"one/to", "two/to", "three/to", "four/to", "five/to"};
    static const char *const targets[] = {"../two", "../three", "../four", "../five", "../bin"};
    CHECK(test, shfind_kit_open());
    for (size_t index = 0; index < SHFIND_LINKS + 1; index++)
        CHECK(test, shfind_kit_set(names[index], TREEROWS_LINK, core_str_from_cstr(targets[index])));
    answers(test, "grep~-R~count~two", SHFIND_DONE);
    CHECK_EQ_STR(test, g_said.output, "two/to/to/to/to/run.sh:echo count\n");
    answers(test, "grep~-R~count~one", SHFIND_NOT_OURS);
    CHECK_EQ_U64(test, g_said.output_length, 0);
}

static void t_a_long_line_is_not_ours_for_a_heavy_pattern(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    memset(g_long, 'x', sizeof g_long);
    core_str_t text = {g_long, sizeof g_long};
    shfind_kit_pipe("grep~-c~xxxx", text, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    CHECK_EQ_STR(test, g_said.output, "1\n");
    shfind_kit_pipe("grep~-c~x.*y", text, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    CHECK_EQ_STR(test, g_said.output, "0\n");
    shfind_kit_pipe("grep~-c~x.*z*.*x", text, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_NOT_OURS);
}

static void t_more_than_we_hold_is_not_ours(ctest_t *test) {
    static char pattern[LONG_PATTERN];
    static core_str_t words[2 * MANY_GLOBS + 3];
    shfind_call call = {0};
    CHECK(test, shfind_kit_open());
    shfind_kit_split("grep~-F~x~main.c", words, &call);
    memset(pattern, 'a', sizeof pattern);
    words[2] = (core_str_t){pattern, 1000};
    shfind_kit_call(&call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    words[2].len = SHFIND_PATTERN + 1;
    shfind_kit_call(&call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_NOT_OURS);
    words[0] = core_str_from_cstr("rg");
    words[1] = core_str_from_cstr("count");
    for (size_t index = 0; index < MANY_GLOBS; index++) {
        words[2 + 2 * index] = core_str_from_cstr("-g");
        words[3 + 2 * index] = core_str_from_cstr("*.c");
    }
    call.count = 2 * SHFIND_GLOBS + 2;
    shfind_kit_call(&call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    call.count += 2;
    shfind_kit_call(&call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_NOT_OURS);
}

static void t_too_many_words_are_not_ours(ctest_t *test) {
    static core_str_t words[SHFIND_WORDS + 1];
    shfind_call call = {0};
    CHECK(test, shfind_kit_open());
    shfind_kit_split("grep~count", words, &call);
    for (size_t index = call.count; index <= SHFIND_WORDS; index++) words[index] = core_str_from_cstr("empty");
    call.count = SHFIND_WORDS;
    shfind_kit_call(&call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    call.count++;
    shfind_kit_call(&call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_NOT_OURS);
    call.count = 0;
    shfind_kit_call(&call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_NOT_OURS);
}

static void t_contents_that_are_not_there_are_not_ours(ctest_t *test) {
    CHECK(test, shfind_kit_open());
    shfind_kit_hide_contents();
    answers(test, "grep~count~main.c", SHFIND_NOT_OURS);
    answers(test, "rg~count", SHFIND_NOT_OURS);
    answers(test, "rg~--files", SHFIND_DONE);
}

CTEST_SUITE("shfind_refusal", {"an_unknown_option_is_not_ignored", t_an_unknown_option_is_not_ignored},
    {"a_form_we_do_not_know_is_not_guessed", t_a_form_we_do_not_know_is_not_guessed},
    {"a_pattern_that_is_unclear_is_not_ours", t_a_pattern_that_is_unclear_is_not_ours},
    {"strange_patterns_that_are_clear_are_answered", t_strange_patterns_that_are_clear_are_answered},
    {"a_glob_that_is_unclear_is_not_ours", t_a_glob_that_is_unclear_is_not_ours},
    {"signs_beyond_ascii_are_refused_where_they_matter", t_signs_beyond_ascii_are_refused_where_they_matter},
    {"the_signs_on_which_all_agree", t_the_signs_on_which_all_agree},
    {"a_file_with_a_mark_is_not_ours_for_rg", t_a_file_with_a_mark_is_not_ours_for_rg},
    {"a_late_zero_byte_is_not_ours", t_a_late_zero_byte_is_not_ours}, {"an_ignore_file_is_not_ours_for_rg", t_an_ignore_file_is_not_ours_for_rg},
    {"a_link_in_a_circle_is_not_ours", t_a_link_in_a_circle_is_not_ours},
    {"two_links_in_a_circle_are_seen_at_once", t_two_links_in_a_circle_are_seen_at_once},
    {"a_link_to_itself_or_out_is_not_ours", t_a_link_to_itself_or_out_is_not_ours}, {"links_to_folders_have_a_limit", t_links_to_folders_have_a_limit},
    {"a_long_line_is_not_ours_for_a_heavy_pattern", t_a_long_line_is_not_ours_for_a_heavy_pattern},
    {"more_than_we_hold_is_not_ours", t_more_than_we_hold_is_not_ours}, {"too_many_words_are_not_ours", t_too_many_words_are_not_ours},
    {"contents_that_are_not_there_are_not_ours", t_contents_that_are_not_there_are_not_ours})
