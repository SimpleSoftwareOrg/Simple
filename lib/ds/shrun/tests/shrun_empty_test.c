#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shrun/tests/shrun_kit.h"

enum {
    SHRUN_EMPTY_BUDGET = 1000000,
    SHRUN_EMPTY_SLOTS = 8
};

static shrun_kit_said g_said;
static shrun_word g_table[16];
static shrun_ask g_ask;
static shrun *g_tree;
static size_t g_count;
static shrun_kind g_kinds[SHRUN_EMPTY_SLOTS];
static char g_paths[SHRUN_EMPTY_SLOTS][TREEROWS_PATH_ROOM];
static size_t g_lens[SHRUN_EMPTY_SLOTS];
static bool g_is_remove;

static void record_path(shrun_kind kind, core_str_t base, const char *tail) {
    size_t tail_len = strlen(tail);
    if (g_count >= SHRUN_EMPTY_SLOTS || base.len + tail_len >= TREEROWS_PATH_ROOM) return;
    memcpy(g_paths[g_count], base.ptr, base.len);
    memcpy(g_paths[g_count] + base.len, tail, tail_len);
    g_kinds[g_count] = kind;
    g_lens[g_count] = base.len + tail_len;
    g_count++;
}

static void record_child(core_str_t folder, core_str_t name) {
    if (g_count >= SHRUN_EMPTY_SLOTS || folder.len + 1u + name.len >= TREEROWS_PATH_ROOM) return;
    memcpy(g_paths[g_count], folder.ptr, folder.len);
    g_paths[g_count][folder.len] = '/';
    memcpy(g_paths[g_count] + folder.len + 1u, name.ptr, name.len);
    g_kinds[g_count] = SHRUN_GONE;
    g_lens[g_count] = folder.len + 1u + name.len;
    g_count++;
}

static shrun_answer remove_one(core_str_t path) {
    treerows_entry entry = {0};
    treerows_cursor cursor = {0};
    if (!shrun_tree_find(g_tree, path, &entry)) {
        return g_tree->answer == SHRUN_MORE ? SHRUN_DONE : SHRUN_NOT_OURS;
    }
    if (entry.row != NULL) {
        record_path(SHRUN_GONE, path, "");
        return SHRUN_DONE;
    }
    while (shrun_tree_list(g_tree, path, &cursor, &entry)) {
        if (entry.row != NULL) record_child(path, entry.name);
    }
    return g_tree->answer == SHRUN_MORE ? SHRUN_DONE : SHRUN_NOT_OURS;
}

static shrun_answer copy_or_move(core_str_t target) {
    treerows_entry entry = {0};
    bool found = shrun_tree_find(g_tree, target, &entry);
    if (g_tree->answer != SHRUN_MORE) return SHRUN_NOT_OURS;
    record_path(SHRUN_FILE, target, (found && entry.row == NULL) ? "/deep/two.c" : "/two.c");
    return SHRUN_DONE;
}

static void empty_begin(void *context, const shrun_ask *ask) {
    (void)context;
    g_ask = *ask;
    g_tree = ask->tree;
    g_count = 0;
    g_is_remove = core_str_eq(ask->words[0], core_str_from_cstr("rm"));
}

static shrun_answer empty_turn(void *context, size_t budget, shrun_text *output, shrun_text *errors) {
    (void)context;
    (void)budget;
    (void)output;
    (void)errors;
    if (!g_is_remove) return copy_or_move(g_ask.words[g_ask.count - 1u]);
    for (size_t index = 1; index < g_ask.count; index++) {
        core_str_t word = g_ask.words[index];
        if (core_str_eq(word, core_str_from_cstr("-r"))) continue;
        if (remove_one(word) != SHRUN_DONE) return SHRUN_NOT_OURS;
    }
    return SHRUN_DONE;
}

static void empty_end(void *context, shrun_end *end) {
    (void)context;
    end->exit_code = 0;
    end->changes = g_count;
}

static bool empty_change(void *context, size_t index, shrun_change *change) {
    (void)context;
    if (index >= g_count) return false;
    *change = (shrun_change){
        .kind = g_kinds[index],
        .mode = g_kinds[index] == SHRUN_GONE ? TREEROWS_GONE : TREEROWS_PLAIN,
        .path = {g_paths[index], g_lens[index]},
        .content = core_str_from_cstr("x"),
    };
    return true;
}

static const shrun_tool g_empty_tool = {NULL, empty_begin, empty_turn, empty_end, empty_change};

static void run_case(const char *line) {
    size_t base_count = 0;
    const shrun_word *base = shrun_words_table(true, &base_count);
    shrun_call spec = {0};
    size_t count = 0;
    for (size_t index = 0; index < base_count; index++) {
        if (core_str_eq(base[index].name, core_str_from_cstr("rm"))) continue;
        g_table[count] = base[index];
        count++;
    }
    g_table[count] = (shrun_word){core_str_from_cstr("rm"), &g_empty_tool, true};
    count++;
    g_table[count] = (shrun_word){core_str_from_cstr("mv"), &g_empty_tool, true};
    count++;
    g_table[count] = (shrun_word){core_str_from_cstr("cp"), &g_empty_tool, true};
    count++;
    spec.words = g_table;
    spec.count = count;
    spec.place = core_str_from_cstr("/tree");
    spec.tree = shrun_kit_port();
    shrun_kit_run_custom(line, &spec, SHRUN_EMPTY_BUDGET, &g_said);
}

static void check_not_ours_case(ctest_t *test, const char *line) {
    CHECK(test, shrun_kit_open());
    run_case(line);
    CHECK(test, g_said.answer == SHRUN_NOT_OURS);
    CHECK(test, g_said.zero_changes);
    CHECK(test, g_said.tree_same);
}

static void t_emptied_target_is_not_ours(ctest_t *test) {
    static const char *const cases[] = {
        "rm lib-a/*; mv lib/deep lib-a",
        "rm lib-a/*; cp -r lib/deep lib-a",
        "rm -r lib-a; mv lib/deep lib-a",
        "rm -r lib-a; cp -r lib/deep lib-a",
        "mv lib/deep nope; rm nope/*; mv lib/deep nope",
        "mv lib/deep nope; rm nope/*; cp -r lib/deep nope",
        "mv lib/deep nope/sub; rm nope/sub/*; mv lib/deep nope",
        "rm x1; mv lib/deep x1; rm x1/*; mv lib/deep x1",
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check_not_ours_case(test, cases[index]);
}

static void t_emptied_folder_of_the_line(ctest_t *test) {
    static const char *const cases[] = {
        "mv lib/deep nope; rm nope/*; echo a > nope",
        "mv lib/deep nope; rm nope/*; echo a > nope/new",
        "mv lib/deep nope; rm nope/*; true < nope",
        "mv lib/deep nope; rm nope/*; echo n*",
        "mv lib/deep lib/nope; rm lib/nope/*; echo lib/*",
        "mv lib/deep lib/nope; rm lib/nope/*; echo l*b/nope",
        "rm lib/deep/*; echo l*b/deep",
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check_not_ours_case(test, cases[index]);
}

static void check_done_case(ctest_t *test, const char *line, const char *expected) {
    CHECK(test, shrun_kit_open());
    run_case(line);
    CHECK(test, g_said.answer == SHRUN_DONE);
    CHECK_EQ_STR(test, g_said.changes, expected);
}

static void t_empty_folder_never_filled(ctest_t *test) {
    check_done_case(test, "folder empty; mv lib/deep empty", "empty/deep/two.c=x");
    check_done_case(test, "folder empty; cp -r lib/deep empty", "empty/deep/two.c=x");
    check_done_case(test, "mv lib/deep nope", "nope/two.c=x");
    check_done_case(test, "cp -r lib/deep nope", "nope/two.c=x");
    check_done_case(test, "rm x1; mv lib/deep x1", "x1-|x1/two.c=x");
    check_done_case(test, "rm x1; echo a > x1", "x1=a\n");
    check_done_case(test, "mv lib/deep nope; rm nope/*; echo lib-a/* > seen", "seen=lib-a/one.c\n");
    check_done_case(test, "rm x1; echo l*b/one.c x* > seen", "seen=lib/one.c x2\n|x1-");
}

CTEST_SUITE("shrun_empty",
            {"emptied_target_is_not_ours", t_emptied_target_is_not_ours},
            {"emptied_folder_of_the_line", t_emptied_folder_of_the_line},
            {"empty_folder_never_filled", t_empty_folder_never_filled})
