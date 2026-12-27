#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shrun/tests/shrun_kit.h"

enum {
    SHRUN_ORDER_BUDGET = 1000000
};

static shrun_kit_said g_said;
static shrun *g_tree;
static shrun_word g_table[16];
static core_str_t g_mode;
static core_str_t g_old;
static size_t g_count;
static shrun_change g_items[3];
static const char *g_write_path = "x1";

static void check_not_ours(ctest_t *test, const char *line) {
    CHECK(test, shrun_kit_open());
    shrun_kit_run(line, SHRUN_ORDER_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    CHECK(test, g_said.tree_same);
}

static void check_done(ctest_t *test, const char *line, const char *out, const char *changes) {
    CHECK(test, shrun_kit_open());
    shrun_kit_run(line, SHRUN_ORDER_BUDGET, &g_said);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK(test, g_said.clean);
    CHECK_EQ_U64(test, g_said.exit_code, 0);
    CHECK_EQ_STR(test, g_said.output, out);
    CHECK_EQ_STR(test, g_said.changes, changes);
}

static void order_begin(void *context, const shrun_ask *ask) {
    (void)context;
    g_tree = ask->tree;
    g_mode = ask->count > 1u ? ask->words[1] : (core_str_t){0};
    g_count = 0;
}

static void put_item(size_t index, const char *path, core_str_t content) {
    g_items[index] = (shrun_change){
        .kind = SHRUN_FILE,
        .mode = TREEROWS_PLAIN,
        .path = core_str_from_cstr(path),
        .content = content,
    };
}

static bool fill_pair(core_str_t mode, core_str_t next) {
    if (core_str_eq(mode, core_str_from_cstr("ab"))) {
        put_item(0, "a", next);
        put_item(1, "b", g_old);
        g_count = 2;
        return true;
    }
    if (core_str_eq(mode, core_str_from_cstr("ba"))) {
        put_item(0, "b", g_old);
        put_item(1, "a", next);
        g_count = 2;
        return true;
    }
    if (core_str_eq(mode, core_str_from_cstr("same"))) {
        put_item(0, "a", g_old);
        put_item(1, "b", g_old);
        g_count = 2;
        return true;
    }
    return false;
}

static bool fill_more(core_str_t mode, core_str_t next) {
    if (core_str_eq(mode, core_str_from_cstr("abc"))) {
        put_item(0, "a", next);
        put_item(1, "c", core_str_from_cstr("other\n"));
        put_item(2, "b", g_old);
        g_count = 3;
        return true;
    }
    if (core_str_eq(mode, core_str_from_cstr("twice"))) {
        put_item(0, "a", next);
        put_item(1, "a", g_old);
        g_count = 2;
        return true;
    }
    if (core_str_eq(mode, core_str_from_cstr("empty"))) {
        put_item(0, "a", next);
        put_item(1, "a", (core_str_t){0});
        g_count = 2;
        return true;
    }
    return false;
}

static shrun_answer multi_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    treerows_entry entry = {0};
    core_str_t next = core_str_from_cstr("new\n");
    (void)context;
    (void)budget;
    (void)output;
    (void)errors;
    if (!shrun_tree_find(g_tree, core_str_from_cstr("a"), &entry) || entry.row == NULL) return SHRUN_NOT_OURS;
    if (!shrun_tree_bytes(g_tree, entry.row, &g_old)) return SHRUN_NOT_OURS;
    if (fill_pair(g_mode, next) || fill_more(g_mode, next)) return SHRUN_DONE;
    return SHRUN_NOT_OURS;
}

static void multi_end(void *context, shrun_end *end) {
    (void)context;
    end->exit_code = 0;
    end->changes = g_count;
}

static bool multi_change(void *context, size_t index, shrun_change *change) {
    (void)context;
    if (index >= g_count) return false;
    *change = g_items[index];
    return true;
}

static shrun_answer write_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    (void)context;
    (void)budget;
    (void)output;
    (void)errors;
    put_item(0, g_write_path, core_str_from_cstr("q"));
    g_count = 1;
    return SHRUN_DONE;
}

static const shrun_tool g_multi_tool = {NULL, order_begin, multi_turn, multi_end, multi_change};
static const shrun_tool g_write_tool = {NULL, order_begin, write_turn, multi_end, multi_change};

static void run_custom(const char *line) {
    size_t base_count = 0;
    const shrun_word *base = shrun_words_table(true, &base_count);
    shrun_call spec = {0};
    memcpy(g_table, base, base_count * sizeof g_table[0]);
    g_table[base_count] = (shrun_word){core_str_from_cstr("multi"), &g_multi_tool, true};
    g_table[base_count + 1u] = (shrun_word){core_str_from_cstr("write"), &g_write_tool, true};
    spec.words = g_table;
    spec.count = base_count + 2u;
    spec.place = core_str_from_cstr("/tree");
    spec.tree = shrun_kit_port();
    shrun_kit_run_custom(line, &spec, SHRUN_ORDER_BUDGET, &g_said);
}

static void t_an_open_input_cannot_be_changed(ctest_t *test) {
    static const char *const cases[] = {
        "cat < x1 > x1",
        "cat < x1 >> x1",
        "cat < x1 2> x1",
        "(echo b > x1; cat) < x1",
        "(echo b >> x1; cat) < x1",
        "(rm x1; cat) < x1",
        "for f in a; do echo b > x1; done < x1",
        "for f in a; do rm x1; done < x1",
        "if true; then echo b > x1; fi < x1",
        "(echo b > x1 | cat) < x1",
        "(echo b > x1) < x1",
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check_not_ours(test, cases[index]);
    CHECK(test, shrun_kit_open());
    g_write_path = "x1";
    run_custom("(write; cat) < x1");
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    check_done(test, "(cat x1) < x1", "1\n", "");
    check_done(test, "(cat < x1) < x1", "1\n", "");
    check_done(test, "(cat x1; cat) < x1", "1\n1\n", "");
    check_done(test, "cat < x1; echo b > x1", "1\n", "x1=b\n");
    check_done(test, "cat < x1 < x2 > x1", "", "x1=2\n");
    check_done(test, "echo b > x1 < x1", "", "x1=b\n");
}

static void t_writing_then_reading_same_input(ctest_t *test) {
    static const char *const blocked[] = {
        "(echo b; first) > x1 < x1",
        "(echo b; count) > x1 < x1",
        "(echo b; cat) > x1 < x1",
        "(echo b; upper) > x1 < x1",
        "echo a > n; (echo b; first) > n < n",
        "echo a > n; (echo b; count) > n < n",
        "for f in a; do echo b; count; done > x1 < x1",
        "if true; then echo b; count; fi > x1 < x1",
        "(count; count) > x1 < x1",
        "(fail b; count) 2> x1 < x1",
        "(echo b; first | cat) > x1 < x1",
        "(echo b; first > /dev/null) > x1 < x1",
        "(echo b; first) > x1 < ./x1",
        "echo a > n; (echo b; first) >> n < n",
        "count > x1 < x1",
    };
    for (size_t index = 0; index < sizeof blocked / sizeof blocked[0]; index++) check_not_ours(test, blocked[index]);
    CHECK(test, shrun_kit_open());
    shrun_kit_run("(echo b; first) > x1 < x1", 1, &g_said);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    check_done(test, "(echo b; echo c) > x1 < x1", "", "x1=b\nc\n");
    check_done(test, "(echo b; count < x2) > x1 < x1", "", "x1=b\n1\n");
    check_done(test, "(echo b; true | cat) > x1 < x1", "", "x1=b\n");
    check_done(test, "(cat; echo b) > x1 < x1", "", "x1=b\n");
    check_done(test, "cat > x1 < x1", "", "x1=");
}

static void t_many_changes_keep_old_bytes(ctest_t *test) {
    CHECK(test, shrun_kit_open());
    run_custom("echo old > a; multi ab");
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "a=new\n|b=old\n");
    run_custom("echo old > a; multi ba");
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "a=new\n|b=old\n");
    run_custom("echo old > a; multi abc");
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "a=new\n|b=old\n|c=other\n");
    run_custom("echo old > a; multi same");
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "a=old\n|b=old\n");
    run_custom("echo old > a; multi twice");
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "a=old\n");
    run_custom("echo old > a; multi empty");
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, "a=");
    CHECK_EQ_U64(test, shrun_kit_last_run()->made_count, 0);
    CHECK_EQ_U64(test, shrun_kit_last_run()->made_bytes, 0);
}

CTEST_SUITE("shrun_order",
            {"an_open_input_cannot_be_changed", t_an_open_input_cannot_be_changed},
            {"writing_then_reading_same_input", t_writing_then_reading_same_input},
            {"many_changes_keep_old_bytes", t_many_changes_keep_old_bytes})
