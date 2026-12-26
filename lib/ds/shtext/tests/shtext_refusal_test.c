#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/shtext/tests/shtext_kit.h"

enum { WHOLE = 1 << 20 };

static shtext_kit_said g_said;

static void check_refused(ctest_t *test, const char *const *lines, size_t count, const char *input) {
    for (size_t index = 0; index < count; index++) {
        shtext_kit_asked asked = {lines[index], core_str_from_cstr(input), WHOLE, SHTEXT_KIT_ROOM};
        shtext_kit_run(&asked, &g_said);
        CHECK_EQ_STR(test, g_said.answer == SHTEXT_NOT_OURS ? lines[index] : "was accepted", lines[index]);
    }
}

static void t_an_unknown_option_is_not_ignored(ctest_t *test) {
    static const char *const lines[] = {
        "sed\037-s\037p\037abc",
        "sed\037-i.bak\037p\037abc",
        "sed\037-ie\037p\037abc",
        "sed\037--expression=p\037abc",
        "sed\037-z\037p\037abc",
        "sort\037-V\037abc",
        "sort\037-c\037abc",
        "sort\037-s\037abc",
        "sort\037-b\037abc",
        "sort\037--reverse\037abc",
        "sort\037-o\037x\037abc",
        "uniq\037-i\037abc",
        "uniq\037-f1\037abc",
        "cut\037-s\037-f1\037abc",
        "cut\037--complement\037-f1\037abc",
        "tr\037-t\037a\037b",
        "tac\037-s\037x\037abc",
        "paste\037-d,\037abc",
    };
    CHECK(test, shtext_kit_open());
    check_refused(test, lines, sizeof lines / sizeof lines[0], "");
}

static const char *const g_sed_refused[] = {
    "sed\037y/a/b/\037abc",
    "sed\037N\037abc",
    "sed\037h;G\037abc",
    "sed\037n\037abc",
    "sed\037D\037abc",
    "sed\037b\037abc",
    "sed\037ta\037abc",
    "sed\037w x\037abc",
    "sed\037{p}\037abc",
    "sed\037#n\037abc",
    "sed\037s/a/b/w x\037abc",
    "sed\037s/a/b/e\037abc",
    "sed\037s/a/b/m\037abc",
    "sed\037q5\037abc",
    "sed\0371~2p\037abc",
    "sed\0370,/a/p\037abc",
    "sed\037\\,a,p\037abc",
    "sed\0371,3q\037abc",
    "sed\037a\037abc",
    "sed\037p p\037abc",
    "sed\037s/a/b\037abc",
    "sed\037s/a/b/gg\037abc",
    "sed\037s/a/b/0\037abc",
    "sed\037s/a/x\ny/\037abc",
    "sed\0371a\\   \nx\037abc",
    "sed\0371i\\   \n  lead\037abc",
    "sed\0371i\\\\\n#x\037abc",
    "sed\0371a\\\\\np\037abc",
    "sed\0371a\\\\\\\np\037abc",
    "sed\037s//b/\037abc",
    "sed\037s/a/\\2/\037abc",
    "sed\037s/a/\\U&/\037abc",
    "sed\037s/a\\nb/x/\037abc",
    "sed\037s/[/]/x/\037abc",
    "sed\037s/\\d/x/\037abc",
    "sed\037s/[\\n]/x/\037abc",
    "sed\037p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;p;\037abc",
    "sed\037/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;/a/p;\037abc",
    "sed\037-e",
    "sed\037-E\037s/x)/y/\037abc",
    "sed\037-E\037s/(a))/x/\037abc",
    "sed\037-E\037s/a{/x/\037abc",
    "sed\037-E\037s/a{x}/x/\037abc",
    "sed\037-E\037s/a{1,x}/x/\037abc",
    "sed\037-E\037s/a{,}/x/\037abc",
    "sed\037s/a**/X/\037abc",
    "sed\037s/a\\{1,2\\}\\{3\\}/X/\037abc",
    "sed\037s/a*\\{1,2\\}/X/\037abc",
    "sed\037s/a\\+\\{1,2\\}/X/\037abc",
    "sed\037s/a\\?\\{1,2\\}/X/\037abc",
    "sed\037s/a\\{1,\\}*/X/\037abc",
    "sed\037s/a\\{,2\\}*/X/\037abc",
    "sed\037s/a\\{0\\}*/X/\037abc",
    "sed\037s/a\\{0\\}\\{0\\}/X/\037abc",
    "sed\037s/\\(a\\)\\{1,2\\}\\{2\\}/X/\037abc",
    "sed\037-E\037s/(\\w+){,2}/\\1/g\037abc",
    "sed\037-E\037s/(a+){,2}/<\\1>/g\037abc",
    "sed\037s/\\(a\\+\\)\\{,2\\}/<\\1>/g\037abc",
    "sed\037-E\037s/([ab]+){,2}/<\\1>/g\037abc",
    "sed\037-E\037s/(a+|b){,2}/<\\1>/\037abc",
    "sed\037-E\037s/(a*){1,2}/<\\1>/\037abc",
    "sed\037-E\037s/((a)b){2}/<\\2>/\037abc",
    "sed\037-E\037s/(a)+/<\\1>/\037abc",
};

static void check_done(ctest_t *test, const char *line, const char *input, const char *output) {
    shtext_kit_run(&(shtext_kit_asked){line, core_str_from_cstr(input), WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_STR(test, g_said.answer == SHTEXT_DONE ? line : "was refused", line);
    CHECK_EQ_STR(test, g_said.output, output);
}

static const char *const g_unsure[] = {
    "sed\037-E\037s/(|foo)(bar|foobar)/<\\1|\\2>/",
    "sed\037s/\\(\\|a\\)a\\?/<\\1>/",
    "sed\037-E\037s/(a|)a?/<\\1>/",
    "sed\037s/\\(a\\|\\)a\\?/<\\1>/",
    "sed\037-E\037s/(a{0}|a)a?/<\\1>/",
    "sed\037s/\\(a\\{0\\}\\|a\\)a\\?/<\\1>/",
    "sed\037-E\037s/(b*|a)a?/<\\1>/",
    "sed\037-E\037s/(b?|a)a?/<\\1>/",
    "sed\037s/\\(b\\?\\|a\\)a\\?/<\\1>/",
    "sed\037-E\037s/(b{,2}|a)a?/<\\1>/",
    "sed\037-E\037s/((b?)|a)a?/<\\1>/",
    "sed\037-E\037s/(b)(c|a?b*)/<\\1>/",
    "sed\037-E\037s/(foo)$|foo/<\\1>/",
    "sed\037-E\037s/^(foo)|foo/<\\1>/",
    "sed\037s/\\(foo\\)$\\|foo/<\\1>/",
    "sed\037-E\037s/([a-z]+\\b)|([a-z]+)/<\\1|\\2>/",
    "sed\037-E\037s/(foo\\>|fo)o?/<\\1>/g",
    "sed\037-E\037s/(fo|\\<foo)o?/<\\1>/g",
    "sed\037-E\037s/(\\/)?(\\/|$)/<\\1|\\2>/",
    "sed\037-E\037s/((a$)|b)/<\\1>/",
    "sed\037s/\\(.*\\)\\b\\(.*\\)/<\\1|\\2>/",
    "sed\037-E\037s/^([a-z]*)\\b(.*)/<\\1|\\2>/",
    "sed\037-E\037s/(.*)\\<[^a]*/<\\1>/",
    "sed\037-E\037s/\\b(a|b+)\\b(.*)/<\\1>\\2/",
    "sed\037-E\037s/(a\\b)/<\\1>/",
    "sed\037-E\037s/(\\<a)/<\\1>/",
    "sed\037s/\\(a\\)\\b$b/<\\1>/",
    "sed\037s/\\(a\\)\\b$$/<\\1>/",
    "sed\037s/\\(a\\)\\b^/<\\1>/",
};

static void t_a_new_text_with_an_unsure_group_is_not_ours(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    check_refused(test, g_unsure, sizeof g_unsure / sizeof g_unsure[0], "foo\n");
    check_done(test, "sed\037-E\037s/^(a|b)$/<\\1>/", "a\nab\n", "<a>\nab\n");
    check_done(test, "sed\037-E\037s/\\b(foo|bar)\\b/<\\1>/g", "foo food bar\n", "<foo> food <bar>\n");
    check_done(test, "sed\037-E\037s/^\\<(foo|bar)\\b$/<\\1>/", "foo\nfoo bar\n", "<foo>\nfoo bar\n");
    check_done(test, "sed\037-E\037s/(foo)\\b bar/<&>/", "a foo bar\n", "a <foo bar>\n");
    check_done(test, "sed\037-E\037s/(a?)(b|c)/<\\1|\\2>/", "ac\nb\n", "<a|c>\n<|b>\n");
    check_done(test, "sed\037-E\037s/(a?b|[*]c)/<\\1>/", "b\n*c\n", "<b>\n<*c>\n");
    check_done(test, "sed\037-E\037s/(^| )foo( |$)/<&>/", "foo\na foo\n", "<foo>\na< foo>\n");
}

static void t_a_word_end_with_a_group_is_not_ours(ctest_t *test) {
    static const char *const lines[] = {
        "sed\037-E\037s/(a).{,2}\\>/X/",
        "sed\037s/\\(a\\).\\{,2\\}\\>/X/",
        "sed\037-E\037s/(.*)\\>(.*)/<\\1|\\2>/",
        "sed\037-E\037s/\\>(a)/X/",
        "sed\037-E\037s/(a)\\>\\b/X/",
        "sed\037-E\037/(a).{,2}\\>/p",
    };
    CHECK(test, shtext_kit_open());
    check_refused(test, lines, sizeof lines / sizeof lines[0], "aa\naa \n");
    check_done(test, "sed\037-E\037s/a.{,2}\\>/X/", "aa\naa \n", "X\nX \n");
    check_done(test, "sed\037-E\037s/(a)\\\\>/X/", "a\\>\n", "X\n");
    check_done(test, "sed\037-E\037s/(a).{,2}\\b/X/", "aa\naa \n", "X\nX \n");
}

static void t_a_repeated_edge_is_not_ours(ctest_t *test) {
    static const char *const lines[] = {
        "sed\037-E\037s/(^ *| )+x/X/",
        "sed\037-E\037s/(^b*|a){2}/X/",
        "sed\037-E\037s/()($.|)+/<&>/g",
        "sed\037s/\\(^a\\)*/X/",
        "sed\037-E\037/((\\ba) ?)?/p",
        "sed\037-E\037/a\\>*/p",
        "sed\037-E\037/(\\<a)*/p",
        "sed\037-E\037/a$*/p",
        "sed\037s/a*\\B/<&>/g",
        "sed\037-E\037/a\\B/p",
    };
    CHECK(test, shtext_kit_open());
    check_refused(test, lines, sizeof lines / sizeof lines[0], "a\n");
    check_done(test, "sed\037s/^*a/X/", "*a\n", "X\n");
    check_done(test, "sed\037-E\037s/^(ab)+$/X/", "abab\n", "X\n");
    check_done(test, "sed\037-E\037s/(\\\\B)+/X/", "a\\B\n", "aX\n");
}

static void t_an_escaped_separator_in_a_set_wants_no_backslash(ctest_t *test) {
    static const char *const on_backslash[] = {
        "sed\037s/[\\/]/x/g",
        "sed\037-E\037s/[^\\/]+/x/",
        "sed\037s,[\\,],x,g",
        "sed\037/[\\/]/d",
    };
    static const char *const on_all[] = {
        "sed\037s/[+-\\/]/x/",
        "sed\037/[+-\\/]/d",
        "sed\037s:[\\:]:x:",
        "sed\037s:[[\\:alpha:]]:x:",
        "sed\037s=[[\\=a=]]=x=",
        "sed\037s/[\\/\\]/x/",
    };
    CHECK(test, shtext_kit_open());
    check_refused(test, on_backslash, sizeof on_backslash / sizeof on_backslash[0], "a\\b/c,d\n");
    check_refused(test, on_all, sizeof on_all / sizeof on_all[0], "a\n");
    check_done(test, "sed\037s/[\\/]/x/g", "a/b/c,d\n", "axbxc,d\n");
    check_done(test, "sed\037-E\037s/[^\\/]+$/x/", "a/b/c,d\n", "a/b/x\n");
    check_done(test, "sed\037s,[]\\,a]\\,,x,g", "a,b],\n", "xbx\n");
    check_done(test, "sed\037/[\\/]/d", "a/b\nab\n", "ab\n");
    check_done(test, "sed\037s/\\[\\/]/x/g", "a[/]\\\n", "ax\\\n");
}

static void t_other_commands_of_sed_are_not_ours(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    check_refused(test, g_sed_refused, sizeof g_sed_refused / sizeof g_sed_refused[0], "");
    check_done(test, "sed\037-E\037s/(a){0,1}/<\\1>/", "a\n", "<a>\n");
    check_done(test, "sed\037-E\037s/(a)(b){2}/<\\1>/", "abb\n", "<a>\n");
}

static void t_a_text_that_may_differ_is_not_ours(ctest_t *test) {
    static const char *const on_words[] = {
        "sed\037s/\\w/x/\037words",
        "sed\037s/x*/-/g\037words",
        "sed\037s/[[:alpha:]]/x/\037words",
        "sed\037s/b/x\\ny/;s/x/z/\037abc",
    };
    static const char *const on_bad[] = {"sed\037s/a/b/"};
    CHECK(test, shtext_kit_open());
    check_refused(test, on_words, sizeof on_words / sizeof on_words[0], "");
    check_refused(test, on_bad, 1, "\377\n");
}

static const char *const g_small_refused[] = {
    "sort\037-k0\037abc",
    "sort\037-k1.2\037abc",
    "sort\037-k1b\037abc",
    "sort\037-k1nh\037abc",
    "sort\037-nh\037abc",
    "sort\037-t\037ab\037abc",
    "sort\037-t",
    "cut\037abc",
    "cut\037-f0\037abc",
    "cut\037-f3-2\037abc",
    "cut\037-f-\037abc",
    "cut\037-f1,,2\037abc",
    "cut\037-d,\037-c1\037abc",
    "cut\037-f1\037-f2\037abc",
    "uniq\037-du\037abc",
    "uniq\037abc\037ten",
    "tr",
    "tr\037a",
    "tr\037a\037b\037c",
    "tr\037z-a\037x",
    "tr\037a\037",
    "tr\037[=a=]\037x",
    "tr\037a\037[x*3]",
    "tr\037[\\141*2]\037x",
    "tr\037[\\n*2]\037x",
    "tr\037[\\t*2]\037x",
    "tr\037[\\r*2]\037x",
    "tr\037[\\\\*2]\037x",
    "tr\037-d\037[\\141*2]",
    "tr\037-s\037[\\141*2]",
    "tr\037-c\037[\\141*2]\037x",
    "tr\037abc\037[\\141*2]",
    "tr\037[:lower:]\037[\\101*26]",
    "tr\037[\\141*0]\037x",
    "tr\037[\\141*]\037x",
    "tr\037[:foo:]\037x",
    "tr\037a\\-b\037x",
    "tr\037[:alpha:]\037[:upper:]",
    "tr\037-d\037a\037b",
    "tr\037-c\037[:lower:]\037ab",
    "tr\037-cs\037[:digit:]\037ab",
    "tr\037-c\037[:space:]\037[a-c]",
    "tr\037-c\037[:lower:]a\037ab",
    "paste\037-s\037-d\037\\\037abc",
    "paste\037-s\037-d\037ab\037abc",
    "cut\037-d\037\n\037-f1\037abc",
};

static void t_other_forms_of_the_small_words_are_not_ours(ctest_t *test) {
    static const char *const cut_utf8[] = {"cut\037-c1"};
    static const char *const rev_no_end[] = {"rev"};
    CHECK(test, shtext_kit_open());
    check_refused(test, g_small_refused, sizeof g_small_refused / sizeof g_small_refused[0], "a\n");
    check_refused(test, cut_utf8, 1, "\320\266\n");
    check_refused(test, rev_no_end, 1, "ab");
    shtext_kit_run(&(shtext_kit_asked){"tr\037-c\037[:lower:]\037aa", core_str_from_cstr("aB\n"), WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "aaa");
    shtext_kit_run(&(shtext_kit_asked){"tr\037-c\037[:space:]\037a-a", core_str_from_cstr("a B\n"), WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "a a\n");
}

static void check_sed_raw(ctest_t *test, const char *script, size_t length) {
    core_str_t words[] = {core_str_from_cstr("sed"), {script, length}};
    shtext_call call = {
        .words = words,
        .count = 2,
        .input = core_str_from_cstr("abc\n"),
        .place = {"/tree", 5},
        .tree = shtext_kit_port(),
        .memory = shtext_kit_memory(),
        .matcher = shtext_kit_matcher(),
    };
    shtext_kit_call(&call, WHOLE, SHTEXT_KIT_ROOM, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_NOT_OURS);
}

static void t_a_nul_in_sed_script_is_not_ours(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    check_sed_raw(test, "s\0a\0b\0", 6);
    check_sed_raw(test, "s/a/\\\0/", 7);
    check_sed_raw(test, "\0", 1);
    check_sed_raw(test, "p\0;q", 4);
    check_sed_raw(test, "\0p", 2);
}

static void t_a_path_that_is_no_file_is_not_ours(ctest_t *test) {
    static const char *const lines[] = {
        "sort\037nope",
        "sort\037lib",
        "sort\037../abc",
        "sort\037lib/../abc",
        "sort\037way",
        "sort\037sub",
        "sort\037-\037-",
        "sed\037-i\037p",
        "sed\037-i\037p\037-",
        "sed\037-i\037p\037abc\037./abc",
    };
    CHECK(test, shtext_kit_open());
    CHECK(test, shtext_kit_set("way", TREEROWS_LINK, "abc"));
    CHECK(test, shtext_kit_set("sub", TREEROWS_REPOSITORY, ""));
    check_refused(test, lines, sizeof lines / sizeof lines[0], "a\n");
    shtext_kit_run(&(shtext_kit_asked){"sort\037/tree/abc", {NULL, 0}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    shtext_kit_run(&(shtext_kit_asked){"sort\037./abc", {NULL, 0}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
}

CTEST_SUITE(
    "shtext_refusal",
    {"an_unknown_option_is_not_ignored", t_an_unknown_option_is_not_ignored},
    {"other_commands_of_sed_are_not_ours", t_other_commands_of_sed_are_not_ours},
    {"a_new_text_with_an_unsure_group_is_not_ours", t_a_new_text_with_an_unsure_group_is_not_ours},
    {"a_word_end_with_a_group_is_not_ours", t_a_word_end_with_a_group_is_not_ours},
    {"a_repeated_edge_is_not_ours", t_a_repeated_edge_is_not_ours},
    {"an_escaped_separator_in_a_set_wants_no_backslash", t_an_escaped_separator_in_a_set_wants_no_backslash},
    {"a_text_that_may_differ_is_not_ours", t_a_text_that_may_differ_is_not_ours},
    {"other_forms_of_the_small_words_are_not_ours", t_other_forms_of_the_small_words_are_not_ours},
    {"a_nul_in_sed_script_is_not_ours", t_a_nul_in_sed_script_is_not_ours},
    {"a_path_that_is_no_file_is_not_ours", t_a_path_that_is_no_file_is_not_ours}
)
