#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shread/tests/shread_golden.h"
#include "lib/ds/shread/tests/shread_kit.h"

enum { BUDGET = 1 << 20, LONG_NAME = 800 };

static shread_kit_said g_said;

static void ask(const char *words, const char *input) {
    shread_kit_asked asked = {words, core_str_from_cstr(input), false, BUDGET, SHREAD_KIT_ROOM};
    shread_kit_run(&asked, &g_said);
}

static void refuses(ctest_t *test, const char *const *lines, size_t count) {
    for (size_t index = 0; index < count; index++) {
        ask(lines[index], "text\n");
        CHECK_EQ_STR(test, g_said.answer == SHREAD_NOT_OURS ? lines[index] : "an answer of ours", lines[index]);
    }
}

static void answers(ctest_t *test, const shread_kit_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        ask(rows[index].words, "");
        CHECK_EQ_STR(test, g_said.answer == SHREAD_DONE ? rows[index].words : "not done", rows[index].words);
        CHECK_EQ_STR(test, g_said.output, rows[index].output);
        CHECK_EQ_STR(test, g_said.errors, "");
        CHECK_EQ_I64(test, g_said.exit_code, 0);
    }
}

static const char *const g_options[] = {
    "ls|-t",
    "ls|-lt|lib",
    "ls|--all",
    "ls|lib|-h",
    "cat|-A|a.txt",
    "cat|-nE|a.txt",
    "cat|--number",
    "head|-q|a.txt",
    "head|-n",
    "head|-v|-n|1|a.txt",
    "head|--lines=2",
    "tail|-f|a.txt",
    "tail|-n|2|-q|no_end",
    "wc|-m|a.txt",
    "wc|-L|a.txt",
    "wc|--lines|a.txt",
    "nl|-w3|a.txt",
    "nl|-b|n|a.txt",
    "nl|-ba|-s:|a.txt",
    "nl|-b|px|a.txt",
    "nl|-b|ab|a.txt",
    "find|.|-size|1",
    "find|-L|.",
    "find|.|-print0",
    "find|.|-name|a|-delete",
    "stat|a.txt",
    "stat|-f|a.txt",
    "stat|-L|-c|%s|a.txt",
    "stat|--format=%s|a.txt",
    "pwd|-P",
    "pwd|a",
    "basename|-a|a|b",
    "basename|-s|c|a.c",
    "dirname|-z|a",
    "echo|-n|a",
    "echo|-e|a",
    "echo|-nE|a",
    "echo|--help",
    "echo|--version",
    "printf|-v|a|b",
    "true|--help",
    "false|-x",
    "test|-w|a.txt",
    "test|-t|1",
    "[|-u|a.txt|]",
};

static void t_an_unknown_option_is_not_ignored(ctest_t *test) {
    CHECK(test, shread_kit_open());
    refuses(test, g_options, sizeof g_options / sizeof g_options[0]);
}

static const char *const g_forms[] = {
    "",
    "awk",
    "/bin/ls",
    "head|-n|x|a.txt",
    "head|-n|+2|a.txt",
    "head|-n|1k|a.txt",
    "head|-n|-|a.txt",
    "head|-5c|a.txt",
    "head|-n|1|-c|5|lines",
    "head|-5|-n|1|lines",
    "tail|-n|x|-n|1|lines",
    "nl|-ba|-bt|a.txt",
    "stat|-c|%s|-c|%n|a.txt",
    "basename|a|--",
    "basename|a|--|b",
    "head|-c|9999999999999999999|a.txt",
    "tail|-n|2b|a.txt",
    "tail|+2|a.txt",
    "tail|-c|+2|lib|a.txt",
    "tail|-n|+0|lib|a.txt",
    "tail|-n|+9|lib",
    "tail|-1|a.txt|no_end",
    "tail|-1|-n2",
    "cat|-|-",
    "wc|-|-",
    "stat|-c|%s",
    "stat|-c|%a|a.txt",
    "stat|-c|%|a.txt",
    "stat|-c|%5s|a.txt",
    "stat|-c|%n|-",
    "basename",
    "basename|a|b|c",
    "dirname",
    "printf",
    "printf|%5s|a",
    "printf|%x|1",
    "printf|%",
    "printf|\\",
    "printf|\\c",
    "printf|\\101",
    "printf|a|b",
    "printf|%d|x",
    "printf|%d|010",
    "printf|%d|-0",
    "printf|%d|",
    "test|a|<|b",
    "test|a|-nt|b",
    "test|a|-a|b",
    "test|1|-eq|x",
    "test|1|-eq|",
    "test|a|b",
    "test|a|=|b|c",
    "test|(|a|)",
    "test|a|=|b|-o|c",
    "[|a",
    "[",
};

static void t_a_form_we_do_not_know_is_not_guessed(ctest_t *test) {
    CHECK(test, shread_kit_open());
    refuses(test, g_forms, sizeof g_forms / sizeof g_forms[0]);
}

static const char *const g_terms[] = {
    "find|.|-o|-print",
    "find|.|-print|-o",
    "find|.|-print|-o|-o|-print",
    "find|.|-not",
    "find|.|-not|-o|-print",
    "find|.|-name",
    "find|.|-print|-name|a.txt|-o|-type|f",
    "find|.|-type|f|-o|-print|-not|-name|a.txt",
    "find|.|-path|./lib/",
    "find|.|-path|/",
    "find|./|-path|./",
    "find|.|-name|a|b",
    "find|.|(|-name|a|)",
    "find|.|-type|b",
    "find|.|-type|f,d",
    "find|.|-type|",
    "find|.|-maxdepth|x",
    "find|.|-maxdepth|-1",
    "find|.|-name|[a",
    "find|.|-name|[",
    "find|.|-name|[]",
    "find|.|-name|[!]",
    "find|.|-name|[[:alpha:]]",
    "find|.|-name|[a\\]]",
    "find|.|-name|a\\",
    "find|.|-name|[z-a]",
    "find|.|-name|[A-z]",
    "find|.|-name|[a-c-e]",
    "find|.|-name|[+--]",
    "find|-",
};

static void t_an_unknown_term_of_find_is_not_ours(ctest_t *test) {
    CHECK(test, shread_kit_open());
    refuses(test, g_terms, sizeof g_terms / sizeof g_terms[0]);
}

static void t_a_path_outside_of_the_tree_is_not_ours(ctest_t *test) {
    static const char *const lines[] = {
        "cat|/etc/hosts", "cat|../a.txt", "ls|..",        "ls|lib/../..", "ls|/",         "ls|/trees",     "ls|/tree/..",
        "find|..",        "find|/",       "test|-e|/etc", "test|-d|..",   "stat|-c|%s|/", "wc|/etc/hosts", "head|a.txt|/etc/hosts",
    };
    CHECK(test, shread_kit_open());
    refuses(test, lines, sizeof lines / sizeof lines[0]);
}

static void t_a_name_that_would_be_quoted_is_not_ours(ctest_t *test) {
    static const char *const lines[] = {"cat|", "cat|a:b", "ls|no such", "head|it's", "find|", "wc|a*", "stat|-c|%s|a\nb"};
    CHECK(test, shread_kit_open());
    refuses(test, lines, sizeof lines / sizeof lines[0]);
}

static void t_another_repository_is_not_looked_into(ctest_t *test) {
    static const char *const lines[] = {
        "ls|other", "ls|other/", "ls|-R", "ls|a.txt|other", "find|.", "find|other", "cat|other/a", "test|-e|other/a", "ls|other/..",
    };
    static const shread_kit_row rows[] = {
        {"ls|-ld|other", "drwxr-xr-x 2 agent agent 4096 Jan  1  1970 other\n"},
        {"find|.|-maxdepth|1|-name|ot*|-type|d", "./other\n"},
        {"find|other|-maxdepth|0", "other\n"},
        {"stat|-c|%n|other", "other\n"},
        {"test|-d|other", ""},
        {"ls|-R|lib-a", "lib-a:\none.c\n"},
    };
    CHECK(test, shread_kit_open());
    CHECK(test, shread_kit_set("other", TREEROWS_REPOSITORY, "commit"));
    refuses(test, lines, sizeof lines / sizeof lines[0]);
    answers(test, rows, sizeof rows / sizeof rows[0]);
    ask("cat|other", "");
    CHECK_EQ_STR(test, g_said.errors, "cat: other: Is a directory\n");
}

static const shread_golden_file g_links[] = {
    {"out", TREEROWS_LINK, "/etc/hosts"},
    {"up", TREEROWS_LINK, "../a.txt"},
    {"loop", TREEROWS_LINK, "loop"},
    {"turn", TREEROWS_LINK, "loop"},
    {"dive", TREEROWS_LINK, "dive/x"},
    {"none", TREEROWS_LINK, ""},
    {"whole", TREEROWS_LINK, "/tree/a.txt"},
    {"top", TREEROWS_LINK, "/tree"},
    {"two", TREEROWS_LINK, "lib/../again"},
    {"lib/back", TREEROWS_LINK, ".."},
};

static void t_links_are_followed_inside_of_the_tree_only(ctest_t *test) {
    static const char *const lines[] = {"cat|out", "cat|up", "cat|loop", "ls|out", "test|-e|loop", "cat|turn/x", "cat|dive", "cat|none"};
    static const shread_kit_row rows[] = {
        {"cat|whole", "one\ntwo\nthree\n"},
        {"cat|lib/back/a.txt", "one\ntwo\nthree\n"},
        {"ls|top/bin", "run.sh\n"},
        {"cat|two", "one\ntwo\nthree\n"},
        {"ls|-d|out", "out\n"},
        {"find|out", "out\n"},
        {"stat|-c|%s|loop", "4\n"},
    };
    CHECK(test, shread_kit_open());
    for (size_t index = 0; index < sizeof g_links / sizeof g_links[0]; index++) {
        CHECK(test, shread_kit_set(g_links[index].path, TREEROWS_LINK, g_links[index].text));
    }
    refuses(test, lines, sizeof lines / sizeof lines[0]);
    answers(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_eight_unfinished_paths_are_the_most(ctest_t *test) {
    static const char *const names[] = {"n1", "n2", "n3", "n4", "n5", "n6", "n7", "n8", "n9"};
    static const char *const texts[] = {"n2/.", "n3/.", "n4/.", "n5/.", "n6/.", "n7/.", "n8/.", "n9/.", "bin/."};
    static const char *const lines[] = {"ls|n1", "ls|n2/."};
    static const shread_kit_row rows[] = {{"ls|n2", "run.sh\n"}, {"ls|n3/.", "run.sh\n"}};
    CHECK(test, shread_kit_open());
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, shread_kit_set(names[index], TREEROWS_LINK, texts[index]));
    }
    refuses(test, lines, sizeof lines / sizeof lines[0]);
    answers(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_contents_that_are_not_there_are_not_ours(ctest_t *test) {
    static const char *const lines[] = {"cat|a.txt", "head|a.txt", "wc|a.txt", "ls|-l|again", "cat|again", "ls|way"};
    static const shread_kit_row rows[] = {{"ls|bin", "run.sh\n"}, {"stat|-c|%s|a.txt", "14\n"}};
    CHECK(test, shread_kit_open());
    shread_kit_hide_contents();
    refuses(test, lines, sizeof lines / sizeof lines[0]);
    answers(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_page_mark_of_nl_is_not_ours(ctest_t *test) {
    static const char *const marks[] = {"a\n\\:\nb\n", "\\:\\:\n", "\\:\\:\\:"};
    static const char *const plain[] = {"a\\:\n", "\\:a\n", "\\:\\:\\:\\:\n", "\\\n", "\\"};
    CHECK(test, shread_kit_open());
    for (size_t index = 0; index < sizeof marks / sizeof marks[0]; index++) {
        ask("nl|-ba", marks[index]);
        CHECK_EQ_U64(test, g_said.answer, SHREAD_NOT_OURS);
    }
    for (size_t index = 0; index < sizeof plain / sizeof plain[0]; index++) {
        ask("nl|-ba", plain[index]);
        CHECK_EQ_U64(test, g_said.answer, SHREAD_DONE);
    }
}

static void t_the_size_of_a_folder_is_fixed(ctest_t *test) {
    static const shread_kit_row rows[] = {{"stat|-c|%s|lib|.", "4096\n4096\n"}};
    CHECK(test, shread_kit_open());
    answers(test, rows, 1);
}

static void t_too_many_words_are_not_ours(ctest_t *test) {
    static core_str_t words[SHREAD_WORDS + 1];
    shread_call call = {.words = words, .count = SHREAD_WORDS, .tree = shread_kit_port()};
    CHECK(test, shread_kit_open());
    for (size_t index = 0; index < SHREAD_WORDS; index++) words[index] = core_str_from_cstr("true");
    shread_kit_call(&call, BUDGET, SHREAD_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_DONE);
    words[SHREAD_WORDS] = words[0];
    call.count++;
    shread_kit_call(&call, BUDGET, SHREAD_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_NOT_OURS);
    call.count = 0;
    shread_kit_call(&call, BUDGET, SHREAD_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_NOT_OURS);
    words[0] = core_str_from_cstr("pwd");
    call.count = 1;
    shread_kit_call(&call, BUDGET, SHREAD_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_NOT_OURS);
}

static void t_a_long_start_of_find_is_not_ours(ctest_t *test) {
    static char start[LONG_NAME];
    core_str_t words[] = {core_str_from_cstr("find"), {start, SHREAD_SHOWN - TREEROWS_PATH_ROOM}};
    shread_call call = {.words = words, .count = 2, .tree = shread_kit_port()};
    CHECK(test, shread_kit_open());
    memset(start, '/', sizeof start);
    memcpy(start, "lib-a", 5);
    shread_kit_call(&call, BUDGET, SHREAD_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_DONE);
    CHECK_EQ_U64(test, g_said.output_length, 2u * words[1].len + 1u + 6u);
    words[1].len++;
    shread_kit_call(&call, BUDGET, SHREAD_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_NOT_OURS);
}

static void t_the_words_we_know(ctest_t *test) {
    static const char *const words[] = {"ls",      "cat",  "head",   "tail", "wc",    "nl",   "find", "stat", "pwd", "basename",
                                        "dirname", "echo", "printf", "true", "false", "test", "["};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) CHECK(test, shread_knows(core_str_from_cstr(words[index])));
    CHECK(test, !shread_knows(core_str_from_cstr("grep")));
    CHECK(test, !shread_knows(core_str_from_cstr("l")));
    CHECK(test, !shread_knows(core_str_from_cstr("")));
}

CTEST_SUITE("shread_refusal", {"an_unknown_option_is_not_ignored", t_an_unknown_option_is_not_ignored},
            {"a_form_we_do_not_know_is_not_guessed", t_a_form_we_do_not_know_is_not_guessed},
            {"an_unknown_term_of_find_is_not_ours", t_an_unknown_term_of_find_is_not_ours},
            {"a_path_outside_of_the_tree_is_not_ours", t_a_path_outside_of_the_tree_is_not_ours},
            {"a_name_that_would_be_quoted_is_not_ours", t_a_name_that_would_be_quoted_is_not_ours},
            {"another_repository_is_not_looked_into", t_another_repository_is_not_looked_into},
            {"links_are_followed_inside_of_the_tree_only", t_links_are_followed_inside_of_the_tree_only},
            {"eight_unfinished_paths_are_the_most", t_eight_unfinished_paths_are_the_most},
            {"contents_that_are_not_there_are_not_ours", t_contents_that_are_not_there_are_not_ours},
            {"a_page_mark_of_nl_is_not_ours", t_a_page_mark_of_nl_is_not_ours},
            {"the_size_of_a_folder_is_fixed", t_the_size_of_a_folder_is_fixed},
            {"too_many_words_are_not_ours", t_too_many_words_are_not_ours},
            {"a_long_start_of_find_is_not_ours", t_a_long_start_of_find_is_not_ours},
            {"the_words_we_know", t_the_words_we_know})
