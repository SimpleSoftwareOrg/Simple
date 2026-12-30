#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shrun/tests/shrun_kit.h"

enum {
    SHRUN_LIMIT_BUDGET = 10000000,
    SHRUN_LIMIT_LINE = 4096,
    SHRUN_LIMIT_BIG = 16777216,
    SHRUN_LIMIT_SOME = 4000000,
    SHRUN_LIMIT_WALK_FILES = 600,
    SHRUN_LIMIT_WALK_DELETED = 512
};

static shrun_kit_said g_said;
static char g_line_buf[SHRUN_LIMIT_LINE];
static char g_big[SHRUN_LIMIT_BIG + 1];
static char g_var_line[SHRUN_VALUES + 64];
static size_t g_walk_calls;
static bool g_walk_found;
static bool g_walk_is_dir;
static shrun *g_walk_run;
static treerows_row g_walk_rows[SHRUN_LIMIT_WALK_FILES];
static char g_walk_names[SHRUN_LIMIT_WALK_FILES][8];
static char g_walk_paths[SHRUN_LIMIT_WALK_FILES][16];

static size_t add_numbers(char *into, size_t at_len, size_t count) {
    for (size_t index = 0; index < count; index++) {
        int wrote = snprintf(into + at_len, 8, "%s%zu", index == 0 ? "" : " ", index);
        if (wrote > 0) at_len += (size_t)wrote;
    }
    return at_len;
}

static void add_text(char *into, size_t *at_len, const char *text) {
    size_t len = strlen(text);
    memcpy(into + *at_len, text, len);
    *at_len += len;
    into[*at_len] = 0;
}

static void build_nested(size_t outer, size_t inner, const char *body, const char *tail) {
    size_t len = 0;
    add_text(g_line_buf, &len, "for a in ");
    len = add_numbers(g_line_buf, len, outer);
    add_text(g_line_buf, &len, "; do for b in ");
    len = add_numbers(g_line_buf, len, inner);
    add_text(g_line_buf, &len, "; do ");
    add_text(g_line_buf, &len, body);
    add_text(g_line_buf, &len, "; done; done");
    add_text(g_line_buf, &len, tail);
}

static void t_a_loop_without_an_end_is_stopped(ctest_t *test) {
    build_nested(100, 100, "echo a > n", "");
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_line_buf, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_STOPPED);
    CHECK(test, g_said.zero_changes);
    CHECK_EQ_U64(test, g_said.exit_code, 1);
    CHECK_EQ_STR(test, g_said.errors, "the line was stopped: more than 10000 turns of its loops; nothing was changed\n");
}

static void t_ten_thousand_turns_are_fine(ctest_t *test) {
    build_nested(100, 99, "true", "");
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_line_buf, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    build_nested(100, 99, "true", "; for c in x; do true; done");
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_line_buf, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_STOPPED);
    CHECK(test, g_said.zero_changes);
}

static void t_two_captures_grow_at_once(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    shrun_kit_run("(echo a; (echo b; fail c) | upper; echo d) 2>&1 | cat", SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_STR(test, g_said.output, "a\nc\nB\nd\n");
}

static void t_a_loop_writes_one_file(ctest_t *test) {
    shrun_change change = {0};
    size_t lines = 0;
    build_nested(40, 40, "echo $a$b > n", "");
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_line_buf, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_U64(test, g_said.change_count, 1);
    build_nested(40, 40, "echo $a$b >> n", "");
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_line_buf, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_U64(test, g_said.change_count, 1);
    CHECK(test, shrun_change_at(shrun_kit_last_run(), 0, &change));
    for (size_t index = 0; index < change.content.len; index++) {
        if (change.content.ptr[index] == '\n') lines++;
    }
    CHECK_EQ_U64(test, lines, 1600);
}

static void t_a_long_text_in_a_pipe(ctest_t *test) {
    for (size_t index = 0; index < SHRUN_LIMIT_BIG; index += 2u) {
        g_big[index] = 'x';
        g_big[index + 1u] = '\n';
    }
    g_big[SHRUN_LIMIT_BIG] = 'x';
    CHECK(test, shrun_kit_open());
    CHECK(test, shrun_kit_set_bytes("big", TREEROWS_PLAIN, (core_str_t){g_big, SHRUN_LIMIT_BIG}));
    shrun_kit_run("cat big | count", SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_STR(test, g_said.output, "8388608\n");
    CHECK(test, shrun_kit_open());
    CHECK(test, shrun_kit_set_bytes("big", TREEROWS_PLAIN, (core_str_t){g_big, SHRUN_LIMIT_BIG + 1u}));
    shrun_kit_run("cat big | count", SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
}

static void check_turns(ctest_t *test, const char *line, size_t budget, size_t turns) {
    CHECK(test, shrun_kit_open());
    CHECK(test, shrun_kit_set_bytes("big", TREEROWS_PLAIN, (core_str_t){g_big, SHRUN_LIMIT_SOME}));
    shrun_kit_run(line, budget, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_said.turns, turns);
}

static void t_what_is_copied_and_hashed_is_paid(ctest_t *test) {
    memset(g_big, 'x', SHRUN_LIMIT_SOME);
    check_turns(test, "echo a >> big", 7000000, 2);
    check_turns(test, "echo a >> big", 9000000, 1);
    check_turns(test, "for f in 1 2 3 4 5 6 7 8; do echo $f >> big; done", 1000000, 9);
    check_turns(test, "cat big > n", 11000000, 2);
    check_turns(test, "cat big > n", 13000000, 1);
    check_turns(test, "(cat big; for f in 1 2 3 4 5 6 7 8; do fail x; done) | count", 100000000, 1);
    check_turns(test, "(cat big; for f in 1 2 3 4 5 6 7 8; do fail x; done) | count", 30000000, 2);
}

static void check_value_turns(ctest_t *test, char fill, const char *tail) {
    size_t len = 0;
    add_text(g_var_line, &len, "A=\"");
    memset(g_var_line + len, fill, 30000u);
    len += 30000u;
    add_text(g_var_line, &len, "\"");
    add_text(g_var_line, &len, tail);
    check_turns(test, g_var_line, 130000, 2);
}

static void t_what_is_listed_and_expanded_is_paid(ctest_t *test) {
    check_turns(test, "for f in 1 2 3 4 5 6 7 8; do true lib/z*; done", 5000, 2);
    check_turns(test, "for f in 1 2 3 4 5 6 7 8; do true lib/zz; done", 5000, 1);
    check_turns(test, "for f in 1 2 3 4 5 6 7 8; do true {,}{,}{,}{,}; done", 8000, 2);
    check_value_turns(test, 'x', "; for f in 1 2 3 4; do B=$A; done");
    check_value_turns(test, 'x', "; for f in 1 2 3 4; do true $A; done");
    check_value_turns(test, ' ', "; for f in 1 2 3 4; do true $A; done");
    check_value_turns(test, 'x', "; B=1 C=1 D=1 E=1; A=$A; B=1 C=1 D=1 E=1");
}

static void t_choices_without_a_word_have_an_end(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    shrun_kit_run("true {,}{,}{,}{,}{,}{,}{,}{,}{,}{,}{,}{,}", SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, shrun_kit_open());
    shrun_kit_run("true {,}{,}{,}{,}{,}{,}{,}{,}{,}{,}{,}{,}{,}", SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
}

static void build_vars_limit(void) {
    size_t len = 0;
    for (size_t index = 0; index < 65u; index++) {
        int wrote = snprintf(g_var_line + len, 16, "%sV%zu=1", index == 0 ? "" : "; ", index);
        if (wrote > 0) len += (size_t)wrote;
    }
}

static void build_var_size_limit(void) {
    size_t len = 0;
    add_text(g_var_line, &len, "A=");
    memset(g_var_line + len, 'x', 32768u);
    len += 32768u;
    g_var_line[len] = 0;
    add_text(g_var_line, &len, "; B=$A$A");
}

static void check_file_limits(ctest_t *test) {
    build_nested(27, 19, "echo > n$a-$b", "");
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_line_buf, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_STOPPED);
    CHECK(test, g_said.zero_changes);
    CHECK_EQ_STR(test, g_said.errors, "the line was stopped: more than 512 files; nothing was changed\n");
    build_nested(16, 32, "echo > n$a-$b", "");
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_line_buf, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_said.change_count, 512);
}

static void t_too_much_of_everything(ctest_t *test) {
    build_vars_limit();
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_var_line, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    build_var_size_limit();
    CHECK(test, shrun_kit_open());
    shrun_kit_run(g_var_line, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    check_file_limits(test);
}

static void init_walk_tree(void) {
    for (size_t index = 0; index < SHRUN_LIMIT_WALK_FILES; index++) {
        snprintf(g_walk_names[index], sizeof g_walk_names[index], "f%03zu", index);
        snprintf(g_walk_paths[index], sizeof g_walk_paths[index], "dir/f%03zu", index);
        g_walk_rows[index] = (treerows_row){.mode = TREEROWS_PLAIN, .size = 1};
    }
    g_walk_calls = 0;
    g_walk_found = false;
    g_walk_is_dir = false;
}

static bool after_cursor(core_str_t name, const treerows_cursor *cursor) {
    size_t shared = name.len < cursor->length ? name.len : cursor->length;
    int cmp = shared == 0 ? 0 : memcmp(name.ptr, cursor->last, shared);
    if (cmp != 0) return cmp > 0;
    return name.len > cursor->length;
}

static bool walk_tree_find(void *context, core_str_t path, treerows_entry *entry) {
    (void)context;
    if (core_str_eq(path, core_str_from_cstr("dir"))) {
        *entry = (treerows_entry){path, NULL};
        return true;
    }
    for (size_t index = 0; index < SHRUN_LIMIT_WALK_FILES; index++) {
        if (core_str_eq(path, core_str_from_cstr(g_walk_paths[index]))) {
            *entry = (treerows_entry){core_str_from_cstr(g_walk_names[index]), &g_walk_rows[index]};
            return true;
        }
    }
    return false;
}

static bool walk_tree_list(void *context, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry) {
    (void)context;
    if (!core_str_eq(folder, core_str_from_cstr("dir"))) return false;
    g_walk_calls++;
    for (size_t index = 0; index < SHRUN_LIMIT_WALK_FILES; index++) {
        core_str_t name = core_str_from_cstr(g_walk_names[index]);
        if (cursor->length != 0 && !after_cursor(name, cursor)) continue;
        memcpy(cursor->last, name.ptr, name.len);
        cursor->length = name.len;
        *entry = (treerows_entry){name, &g_walk_rows[index]};
        return true;
    }
    return false;
}

static bool walk_tree_bytes(void *context, const treerows_row *row, core_str_t *bytes) {
    (void)context;
    (void)row;
    *bytes = core_str_from_cstr("x");
    return true;
}

static const treerows_port g_walk_port = {NULL, walk_tree_find, walk_tree_list, walk_tree_bytes};

static void walk_begin(void *context, const shrun_ask *ask) {
    (void)context;
    g_walk_run = ask->tree;
}

static shrun_answer walk_drop_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    (void)context;
    (void)budget;
    (void)output;
    (void)errors;
    return SHRUN_DONE;
}

static void walk_drop_end(void *context, shrun_end *end) {
    (void)context;
    end->exit_code = 0;
    end->changes = SHRUN_LIMIT_WALK_DELETED;
}

static bool walk_drop_change(void *context, size_t index, shrun_change *change) {
    (void)context;
    if (index >= SHRUN_LIMIT_WALK_DELETED) return false;
    *change = (shrun_change){.kind = SHRUN_GONE, .mode = TREEROWS_GONE, .path = core_str_from_cstr(g_walk_paths[index])};
    return true;
}

static shrun_answer walk_look_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    treerows_entry entry = {0};
    (void)context;
    (void)budget;
    (void)output;
    (void)errors;
    g_walk_calls = 0;
    g_walk_found = shrun_tree_find(g_walk_run, core_str_from_cstr("dir"), &entry);
    g_walk_is_dir = g_walk_found && entry.row == NULL;
    return SHRUN_DONE;
}

static void walk_look_end(void *context, shrun_end *end) {
    (void)context;
    end->exit_code = 0;
    end->changes = 0;
}

static const shrun_tool g_drop_tool = {NULL, walk_begin, walk_drop_turn, walk_drop_end, walk_drop_change};
static const shrun_tool g_look_tool = {NULL, walk_begin, walk_look_turn, walk_look_end, NULL};

static void t_walk_limit_skips_same_length_names(ctest_t *test) {
    shrun_word table[] = {
        {core_str_from_cstr("drop"), &g_drop_tool, true},
        {core_str_from_cstr("look"), &g_look_tool, false},
    };
    shrun_call spec = {.words = table, .count = 2u, .place = core_str_from_cstr("/tree"), .tree = &g_walk_port};
    init_walk_tree();
    CHECK(test, shrun_kit_open());
    shrun_kit_run_custom("drop; look", &spec, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_walk_found);
    CHECK(test, g_walk_is_dir);
    CHECK_EQ_U64(test, g_walk_calls, SHRUN_LIMIT_WALK_DELETED);
}

static void check_walk_turns(ctest_t *test, const char *line, size_t budget, size_t turns) {
    shrun_word table[] = {
        {core_str_from_cstr("drop"), &g_drop_tool, true},
        {core_str_from_cstr("look"), &g_look_tool, false},
    };
    shrun_call spec = {.words = table, .count = 2u, .place = core_str_from_cstr("/tree"), .tree = &g_walk_port};
    init_walk_tree();
    CHECK(test, shrun_kit_open());
    shrun_kit_run_custom(line, &spec, budget, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_said.turns, turns);
}

static void t_what_is_skipped_is_paid(ctest_t *test) {
    check_walk_turns(test, "drop; look", 20000, 2);
    check_walk_turns(test, "drop; look", 50000, 1);
    check_walk_turns(test, "drop; look dir/g*", 120000, 2);
    check_walk_turns(test, "drop; look dir/g*", 200000, 1);
}

static size_t g_work_cost;
static size_t g_work_runs;

static void work_begin(void *context, const shrun_ask *ask) {
    (void)context;
    (void)ask;
}

static shrun_answer work_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    (void)context;
    (void)budget;
    (void)errors;
    g_work_runs++;
    output->bytes[0] = 'x';
    output->length = 1;
    return SHRUN_DONE;
}

static void work_end(void *context, shrun_end *end) {
    (void)context;
    end->exit_code = 0;
    end->changes = 0;
    end->work = g_work_cost;
}

static const shrun_tool g_work_tool = {NULL, work_begin, work_turn, work_end, NULL};

static void run_work_case(const char *line, size_t cost, size_t budget) {
    shrun_word table[] = {{core_str_from_cstr("work"), &g_work_tool, false}};
    shrun_call spec = {.words = table, .count = 1u, .place = core_str_from_cstr("/tree"), .tree = &g_walk_port};
    g_work_cost = cost;
    g_work_runs = 0;
    shrun_kit_run_custom(line, &spec, budget, &g_said);
}

static void t_immediate_word_work_is_paid(ctest_t *test) {
    static shrun_kit_said small;
    build_nested(10, 10, "work", "");
    CHECK(test, shrun_kit_open());
    run_work_case(g_line_buf, 10000u, 250000u);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_work_runs, 100u);
    CHECK(test, g_said.turns > 1u);
    CHECK_EQ_U64(test, g_said.turns, 5u);
    run_work_case(g_line_buf, 10000u, 1u);
    small = g_said;
    run_work_case(g_line_buf, 10000u, 10000000u);
    CHECK(test, small.answer == g_said.answer);
    CHECK_EQ_U64(test, small.exit_code, g_said.exit_code);
    CHECK_EQ_STR(test, small.output, g_said.output);
    CHECK_EQ_STR(test, small.errors, g_said.errors);
    CHECK_EQ_STR(test, small.changes, g_said.changes);
    run_work_case(g_line_buf, 16000000u, 160000000u);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_said.turns, 11u);
    run_work_case("work; work", 0u, 326u);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_said.turns, 3u);
}

static shline g_group_line;

static void t_a_group_child_at_the_last_node(ctest_t *test) {
    size_t len = 0;
    add_text(g_line_buf, &len, "(LC_ALL=C true ");
    for (size_t index = 0; index < 251u; index++) add_text(g_line_buf, &len, "a ");
    add_text(g_line_buf, &len, ")");
    CHECK_EQ_U64(test, shline_read(&g_group_line, (core_str_t){g_line_buf, len}), SHLINE_READ);
    CHECK_EQ_U64(test, g_group_line.count, SHLINE_NODES);
    CHECK(test, shrun_kit_open());
    shrun_kit_run_line(&g_group_line, NULL, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    len = 0;
    add_text(g_line_buf, &len, "true");
    for (size_t index = 0; index < 252u; index++) add_text(g_line_buf, &len, " a");
    CHECK_EQ_U64(test, shline_read(&g_group_line, (core_str_t){g_line_buf, len}), SHLINE_READ);
    CHECK_EQ_U64(test, g_group_line.count, SHLINE_NODES - 3u);
    g_group_line.nodes[0].end = SHLINE_NODES;
    g_group_line.nodes[SHLINE_NODES - 3u] = (shline_node){.kind = SHLINE_PIPE, .end = SHLINE_NODES};
    g_group_line.nodes[SHLINE_NODES - 2u] = (shline_node){.kind = SHLINE_GROUP, .end = SHLINE_NODES};
    g_group_line.nodes[SHLINE_NODES - 1u] = (shline_node){.kind = SHLINE_LIST, .end = SHLINE_NODES};
    g_group_line.count = SHLINE_NODES;
    CHECK(test, shrun_kit_open());
    shrun_kit_run_line(&g_group_line, NULL, SHRUN_LIMIT_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
}

CTEST_SUITE("shrun_limit",
            {"a_loop_without_an_end_is_stopped", t_a_loop_without_an_end_is_stopped},
            {"ten_thousand_turns_are_fine", t_ten_thousand_turns_are_fine},
            {"two_captures_grow_at_once", t_two_captures_grow_at_once},
            {"a_loop_writes_one_file", t_a_loop_writes_one_file},
            {"a_long_text_in_a_pipe", t_a_long_text_in_a_pipe},
            {"what_is_copied_and_hashed_is_paid", t_what_is_copied_and_hashed_is_paid},
            {"what_is_listed_and_expanded_is_paid", t_what_is_listed_and_expanded_is_paid},
            {"choices_without_a_word_have_an_end", t_choices_without_a_word_have_an_end},
            {"what_is_skipped_is_paid", t_what_is_skipped_is_paid},
            {"too_much_of_everything", t_too_much_of_everything},
            {"walk_limit_skips_same_length_names", t_walk_limit_skips_same_length_names},
            {"immediate_word_work_is_paid", t_immediate_word_work_is_paid},
            {"a_group_child_at_the_last_node", t_a_group_child_at_the_last_node})
