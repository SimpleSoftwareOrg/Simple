#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shrun/tests/shrun_kit.h"

enum {
    SHRUN_LINE_BUDGET = 1000000,
    SHRUN_LINE_LONG_PLACE = 520,
    SHRUN_LINE_CTRL_PLACE = 500
};

static shrun_kit_said g_said;
static shline g_line;
static shrun *g_probe_tree;
static bool g_probe_find;
static bool g_probe_emit;
static size_t g_probe_speaks;
static const char *g_probe_path = "z";
static size_t g_probe_end_calls;
static size_t g_probe_change_calls;
static char g_long_place[SHRUN_LINE_LONG_PLACE + 1];
static char g_long_line[SHRUN_LINE_LONG_PLACE + 16];
static shrun_word g_probe_table[13];

static void check_done(ctest_t *test, const char *line, uint8_t code, const char *out) {
    CHECK(test, shrun_kit_open());
    shrun_kit_run(line, SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK(test, g_said.tree_same);
    CHECK_EQ_U64(test, g_said.exit_code, code);
    CHECK_EQ_STR(test, g_said.output, out);
}

static void check_extra(ctest_t *test, const char *line, const char *out, const char *changes) {
    CHECK(test, shrun_kit_open());
    shrun_kit_use_extras(true);
    shrun_kit_run(line, SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.output, out);
    CHECK_EQ_STR(test, g_said.errors, "");
    CHECK_EQ_STR(test, g_said.changes, changes);
}

static void check_budget_not_ours(ctest_t *test, const char *line, size_t budget) {
    CHECK(test, shrun_kit_open());
    shrun_kit_use_extras(true);
    shrun_kit_run(line, budget, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    CHECK(test, g_said.tree_same);
    CHECK_EQ_U64(test, g_said.output_length, 0);
    CHECK_EQ_U64(test, g_said.errors_length, 0);
}

static void check_not_ours(ctest_t *test, const char *line) {
    check_budget_not_ours(test, line, SHRUN_LINE_BUDGET);
}

static void t_a_pipe_gives_the_exit_code_of_its_last_word(ctest_t *test) {
    check_done(test, "false | true", 0, "");
    check_done(test, "true | fail x", 3, "");
    CHECK_EQ_STR(test, g_said.errors, "x\n");
    check_done(test, "! fail x | false", 0, "");
}

static void t_and_stops_at_the_first_failure(ctest_t *test) {
    check_done(test, "true && false && echo a", 1, "");
    check_done(test, "false && echo a || echo b", 0, "b\n");
}

static void t_a_loop_over_files(ctest_t *test) {
    check_done(test, "for f in lib/*.c x?; do cat $f; done", 0, "int one;\n1\n2\n");
}

static void t_a_line_for_the_box_has_changed_nothing(ctest_t *test) {
    check_not_ours(test, "echo a > x; awk a");
    check_not_ours(test, "echo a > x; stop a");
    check_not_ours(test, "rm x1; cat a.txt | awk");
}

static void t_a_word_that_never_runs_is_not_asked(ctest_t *test) {
    check_done(test, "false && awk", 1, "");
    check_done(test, "if false; then stop; fi", 0, "");
}

static void t_what_is_not_ours(ctest_t *test) {
    static const char *const cases[] = {
        "echo $NOPE",
        "PATH=x",
        "A=1 echo a",
        "LC_ALL=x echo a",
        "echo a > ../x",
        "echo a > /etc/x",
        "echo a > /dev/stderr",
        "echo ../*",
        "A='[ab]*'; echo $A",
        "A='a b'; echo x > $A",
        "echo a > new/",
        "for f in a; do echo; done > nope/x",
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        check_not_ours(test, cases[index]);
    }
    CHECK(test, shrun_kit_open());
    shline_read(&g_line, core_str_from_cstr("echo $(ls)"));
    shrun_kit_run_line(&g_line, NULL, SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
}

static void t_a_link_is_not_ours(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    CHECK(test, shrun_kit_set("way", TREEROWS_LINK, "lib"));
    shrun_kit_run("cat < way/one.c", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    shrun_kit_run("echo way/*", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    shrun_kit_run("echo a > way", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    shrun_kit_run("echo w*", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.output, "way with space\n");
}

static void t_one_input_and_two_readers(ctest_t *test) {
    check_not_ours(test, "(cat; cat) < a.txt");
    check_not_ours(test, "cat a.txt | (first; count)");
    check_done(test, "(true; cat) < a.txt", 0, "one\ntwo\nthree\n");
    check_done(test, "cat a.txt | (true; count)", 0, "3\n");
}

static void t_a_file_that_is_being_written(ctest_t *test) {
    check_not_ours(test, "(echo a; cat n) > n");
    check_not_ours(test, "echo a > n; (cat n; echo b) >> n");
    check_not_ours(test, "(echo a > n) > n");
    check_not_ours(test, "(rm n) > n");
    check_not_ours(test, "cat x2 x1 > x1; echo $?");
    check_budget_not_ours(test, "cat x2 x1 > x1; echo $?", 1);
    check_not_ours(test, "cat x2 x1 > x1 && echo ok > n");
    check_done(test, "cat x1 x2 > x1; echo $?", 0, "0\n");
    CHECK_EQ_STR(test, g_said.changes, "x1=2\n");
    check_done(test, "(cat n; echo a) > n", 0, "");
    CHECK_EQ_STR(test, g_said.changes, "n=a\n");
    check_done(test, "echo a >> a.txt | cat a.txt", 0, "one\ntwo\nthree\na\n");
}

static void t_a_folder_inside_of_a_new_one(ctest_t *test) {
    check_extra(test, "folder d/e/f; echo a > d/x; echo b > d/e/y", "", "d/e/y=b\n|d/x=a\n");
    check_extra(test, "folder d/e; echo a > d/e/x; echo d/* *", "d/e a.txt b.txt d lib lib-a no_end with space x1 x2\n", "d/e/x=a\n");
    check_not_ours(test, "folder lib/new/deep; echo lib/*.c");
    check_extra(test, "folder lib/new/deep; echo lib-a/*.c", "lib-a/one.c\n", "");
    check_not_ours(test, "folder d/e; echo *");
    check_not_ours(test, "folder d/e; echo d/*");
    check_not_ours(test, "folder d/e; echo a > d/x; echo d/*");
    check_extra(test, "folder d/e; echo a > d/x; echo d*", "d\n", "d/x=a\n");
    CHECK(test, shrun_kit_open());
    shrun_kit_use_extras(true);
    shrun_kit_run("folder dd; echo a > d/x", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.errors, "d/x: No such file or directory\n");
}

static void t_a_folder_in_the_place_of_a_file(ctest_t *test) {
    check_extra(test, "rm x1; folder x1; echo a > x1/y; cat x1/y; echo x*", "a\nx1 x2\n", "x1-|x1/y=a\n");
}

static void t_a_folder_without_files(ctest_t *test) {
    check_not_ours(test, "rm lib-a/one.c; true < lib-a");
    check_not_ours(test, "rm lib/deep/two.c lib/deep/two.h; true < lib/deep");
    check_done(test, "rm lib-a/one.c; true < lib-a/one.c; echo $?", 0, "1\n");
    check_not_ours(test, "rm lib-a/one.c; echo a > lib-a/x");
    check_not_ours(test, "rm lib-a/one.c; echo lib*");
    check_done(test, "rm lib-a/one.c; cat lib-a/one.c", 1, "");
    CHECK_EQ_STR(test, g_said.errors, "cat: lib-a/one.c: No such file or directory\n");
    CHECK(test, shrun_kit_open());
    shrun_kit_use_extras(true);
    shrun_kit_run("folder new; echo a > new/x; cat new/x", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.output, "a\n");
    CHECK_EQ_STR(test, g_said.changes, "new/x=a\n");
    shrun_kit_run("folder new; echo *", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
}

static void t_what_comes_back_is_no_change(ctest_t *test) {
    check_done(test, "rm a.txt; cat no_end > a.txt; rm a.txt", 0, "");
    CHECK_EQ_STR(test, g_said.changes, "a.txt-");
    check_done(test, "echo a > n; rm n", 0, "");
    CHECK_EQ_STR(test, g_said.changes, "");
    check_done(test, "rm b.txt; echo bee > b.txt", 0, "");
    CHECK_EQ_STR(test, g_said.changes, "");
}

static void t_a_note_stands_behind_the_files(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    shrun_kit_use_extras(true);
    shrun_kit_run("echo a > n && note done b", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "n=a\n|!done b");
    shrun_kit_run("note x; echo a > n", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_STOPPED);
    CHECK(test, g_said.zero_changes);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_STR(test, g_said.errors, "the line was stopped: a change stands behind note, which must be the last; nothing was changed\n");
    shrun_kit_run("echo a > n; (note x) >> n", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_STOPPED);
    CHECK(test, g_said.zero_changes);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_STR(test, g_said.errors, "the line was stopped: a change stands behind note, which must be the last; nothing was changed\n");
}

static void t_a_mode_stays(ctest_t *test) {
    shrun_change change = {0};
    CHECK(test, shrun_kit_open());
    CHECK(test, shrun_kit_set("run.sh", TREEROWS_EXECUTABLE, "echo hi\n"));
    shrun_kit_run("echo a > run.sh", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, shrun_change_at(shrun_kit_last_run(), 0, &change));
    CHECK_EQ_U64(test, change.mode, TREEROWS_EXECUTABLE);
    shrun_kit_run("echo a > n", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, shrun_change_at(shrun_kit_last_run(), 0, &change));
    CHECK_EQ_U64(test, change.mode, TREEROWS_PLAIN);
}

static void t_the_input_of_the_line(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    shrun_kit_run_with("cat | upper", core_str_from_cstr("ab\n"), SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_STR(test, g_said.output, "AB\n");
    shrun_kit_run("cat", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.output, "");
}

static void probe_begin(void *context, const shrun_ask *ask) {
    (void)context;
    g_probe_tree = ask->tree;
    g_probe_end_calls = 0;
    g_probe_change_calls = 0;
}

static shrun_answer probe_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    (void)context;
    (void)budget;
    if (g_probe_speaks != 0) {
        shrun_text *into = g_probe_speaks == 1u ? output : errors;
        into->bytes[0] = 'a';
        into->length = 1;
    }
    if (g_probe_find) {
        shrun_tree_find(g_probe_tree, core_str_from_cstr("n"), &entry);
    } else {
        while (shrun_tree_list(g_probe_tree, (core_str_t){0}, &cursor, &entry)) {}
    }
    return SHRUN_DONE;
}

static void probe_end(void *context, shrun_end *end) {
    (void)context;
    g_probe_end_calls++;
    end->exit_code = 0;
    end->changes = g_probe_emit ? 1u : 0u;
}

static bool probe_change(void *context, size_t index, shrun_change *change) {
    (void)context;
    (void)index;
    g_probe_change_calls++;
    *change = (shrun_change){.kind = SHRUN_FILE, .mode = TREEROWS_PLAIN, .path = core_str_from_cstr(g_probe_path), .content = core_str_from_cstr("q")};
    return true;
}

static const shrun_tool g_probe_tool = {NULL, probe_begin, probe_turn, probe_end, probe_change};

static void run_probe_case(const char *line, bool find_mode, bool emit_change) {
    size_t base_count = 0;
    const shrun_word *base = shrun_words_table(true, &base_count);
    shrun_call spec = {0};
    g_probe_find = find_mode;
    g_probe_emit = emit_change;
    memcpy(g_probe_table, base, base_count * sizeof g_probe_table[0]);
    g_probe_table[base_count] = (shrun_word){core_str_from_cstr("probe"), &g_probe_tool, true};
    spec.words = g_probe_table;
    spec.count = base_count + 1u;
    spec.place = core_str_from_cstr("/tree");
    spec.tree = shrun_kit_port();
    shrun_kit_run_custom(line, &spec, SHRUN_LINE_BUDGET, &g_said);
}

static void t_same_length_deleted_files(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    CHECK(test, shrun_kit_set("d/a1", TREEROWS_PLAIN, "1"));
    CHECK(test, shrun_kit_set("d/a2", TREEROWS_PLAIN, "2"));
    CHECK(test, shrun_kit_set("d/a3", TREEROWS_PLAIN, "3"));
    shrun_kit_run("rm d/a1 d/a2; echo d/*", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.output, "d/a3\n");
    shrun_kit_run("rm d/a1 d/a2; echo *", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    shrun_kit_run("rm d/a1 d/a2; echo x > d/a4", SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "d/a1-|d/a2-|d/a4=x\n");
}

static void t_tool_stops_after_tree_not_ours(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    run_probe_case("folder empty; probe", false, false);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    CHECK_EQ_U64(test, g_probe_end_calls, 0);
    run_probe_case("note hi; folder empty; probe", false, true);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    CHECK_EQ_U64(test, g_probe_end_calls, 0);
    CHECK_EQ_U64(test, g_probe_change_calls, 0);
    run_probe_case("(echo a; probe) > n", true, false);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    CHECK_EQ_U64(test, g_probe_end_calls, 0);
}

static void t_a_word_that_speaks_and_then_looks(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    g_probe_speaks = 1;
    run_probe_case("probe > n", true, false);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    run_probe_case("probe 2> n", true, false);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.output, "a");
    g_probe_speaks = 2;
    run_probe_case("probe 2> n", true, false);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    run_probe_case("probe > n", true, false);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.errors, "a");
    g_probe_speaks = 0;
}

static void t_a_word_writes_where_a_folder_was(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    g_probe_path = "lib-a";
    run_probe_case("rm lib-a/one.c; probe", true, true);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    g_probe_path = "lib-a/two.c";
    run_probe_case("rm lib-a/one.c; probe", true, true);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "lib-a/one.c-|lib-a/two.c=q");
    g_probe_path = "z";
}

static void build_place_glob(size_t len, const char *tail) {
    size_t tail_len = strlen(tail);
    g_long_place[0] = '/';
    memset(g_long_place + 1, 'a', len - 1u);
    g_long_place[len] = 0;
    memcpy(g_long_line, "echo ", 5);
    memcpy(g_long_line + 5, g_long_place, len);
    memcpy(g_long_line + 5 + len, tail, tail_len + 1u);
}

static void t_long_place_glob_is_not_ours(ctest_t *test) {
    size_t word_count = 0;
    const shrun_word *words = shrun_words_table(false, &word_count);
    shrun_call spec = {.words = words, .count = word_count, .tree = shrun_kit_port()};
    CHECK(test, shrun_kit_open());
    build_place_glob(SHRUN_LINE_LONG_PLACE, "/*");
    spec.place = (core_str_t){g_long_place, SHRUN_LINE_LONG_PLACE};
    shrun_kit_run_custom(g_long_line, &spec, SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    build_place_glob(SHRUN_LINE_CTRL_PLACE, "/a*");
    spec.place = (core_str_t){g_long_place, SHRUN_LINE_CTRL_PLACE};
    shrun_kit_run_custom(g_long_line, &spec, SHRUN_LINE_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
}

static void build_redirect_path(const char *prefix, size_t first, size_t second) {
    size_t pos = strlen(prefix);
    memcpy(g_long_line, prefix, pos);
    memset(g_long_line + pos, 'a', first);
    pos += first;
    if (second != 0) {
        g_long_line[pos] = '/';
        pos++;
        memset(g_long_line + pos, 'b', second);
        pos += second;
    }
    g_long_line[pos] = 0;
}

static void t_long_redirect_path_is_not_ours(ctest_t *test) {
    build_redirect_path("echo a > ", 256, 0);
    check_not_ours(test, g_long_line);
    build_redirect_path("echo a > ", 150, 110);
    check_not_ours(test, g_long_line);
    build_redirect_path("cat < ", 256, 0);
    check_not_ours(test, g_long_line);
    build_redirect_path("rm x1; echo a > ", 150, 110);
    check_not_ours(test, g_long_line);
    build_redirect_path("echo a > ", 255, 0);
    check_done(test, g_long_line, 0, "");
    build_redirect_path("echo a > ", 150, 104);
    check_done(test, g_long_line, 1, "");
    CHECK(test, g_said.errors_length != 0);
}

CTEST_SUITE("shrun_line",
            {"a_pipe_gives_the_exit_code_of_its_last_word", t_a_pipe_gives_the_exit_code_of_its_last_word},
            {"and_stops_at_the_first_failure", t_and_stops_at_the_first_failure},
            {"a_loop_over_files", t_a_loop_over_files},
            {"a_line_for_the_box_has_changed_nothing", t_a_line_for_the_box_has_changed_nothing},
            {"a_word_that_never_runs_is_not_asked", t_a_word_that_never_runs_is_not_asked},
            {"what_is_not_ours", t_what_is_not_ours},
            {"a_link_is_not_ours", t_a_link_is_not_ours},
            {"one_input_and_two_readers", t_one_input_and_two_readers},
            {"a_file_that_is_being_written", t_a_file_that_is_being_written},
            {"a_folder_without_files", t_a_folder_without_files},
            {"a_folder_inside_of_a_new_one", t_a_folder_inside_of_a_new_one},
            {"a_folder_in_the_place_of_a_file", t_a_folder_in_the_place_of_a_file},
            {"a_word_writes_where_a_folder_was", t_a_word_writes_where_a_folder_was},
            {"a_word_that_speaks_and_then_looks", t_a_word_that_speaks_and_then_looks},
            {"what_comes_back_is_no_change", t_what_comes_back_is_no_change},
            {"a_note_stands_behind_the_files", t_a_note_stands_behind_the_files},
            {"a_mode_stays", t_a_mode_stays},
            {"the_input_of_the_line", t_the_input_of_the_line},
            {"same_length_deleted_files", t_same_length_deleted_files},
            {"tool_stops_after_tree_not_ours", t_tool_stops_after_tree_not_ours},
            {"long_place_glob_is_not_ours", t_long_place_glob_is_not_ours},
            {"long_redirect_path_is_not_ours", t_long_redirect_path_is_not_ours})
