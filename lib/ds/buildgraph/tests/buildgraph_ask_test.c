#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/buildgraph/tests/buildgraph_kit.h"

static buildgraph_kit_tree g_tree;
static buildgraph g_graph;
static buildgraph g_next;
static buildgraph_work g_work;
static buildgraph_set g_set;
static char g_names[4096];
static char g_outside[4096];
static core_buf_t g_names_buf;
static core_buf_t g_outside_buf;

static void make_base(ctest_t *test) {
    buildgraph_kit_base(&g_tree);
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
}

static bool ask_required(const buildgraph *graph, const buildgraph_set *set, buildgraph_list *list) {
    if (!core_buf_init(&g_names_buf, g_names, sizeof g_names)) return false;
    if (!core_buf_init(&g_outside_buf, g_outside, sizeof g_outside)) return false;
    list->names = &g_names_buf;
    list->outside = &g_outside_buf;
    return buildgraph_required(graph, set, list);
}

static void t_the_parents_of_a_package(ctest_t *test) {
    static const char *const parent_a[] = {"//lib/a-b:b", "//lib/a-b:b_fuzz", "//lib/a-b:b_test", "//lib/a:a",
                                           "//lib/a:a_test"};
    static const char *const parent_b[] = {"//lib/a-b:b", "//lib/a-b:b_fuzz", "//lib/a-b:b_test", "//lib/a/deep:deep",
                                           "//lib/a/deep:words"};
    static const char *const parent_deep[] = {"//lib/a/deep:deep", "//lib/a/deep:words", "//lib/a1:a1"};
    static const char *const parent_a1[] = {"//lib/a1:a1"};
    make_base(test);
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a", &g_set);
    buildgraph_add_parents(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, parent_a, 5u));
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a-b", &g_set);
    buildgraph_add_parents(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, parent_b, 5u));
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a/deep", &g_set);
    buildgraph_add_parents(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, parent_deep, 3u));
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a1", &g_set);
    buildgraph_add_parents(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, parent_a1, 1u));
}

static void t_all_users_and_all_needs(ctest_t *test) {
    static const char *const users_a[] = {"//lib/a-b:b", "//lib/a-b:b_fuzz", "//lib/a-b:b_test", "//lib/a/deep:deep",
                                          "//lib/a1:a1", "//lib/a:a", "//lib/a:a_test"};
    static const char *const users_deep[] = {"//lib/a/deep:deep", "//lib/a/deep:words", "//lib/a1:a1"};
    static const char *const needs_a1[] = {"//lib/a-b:b", "//lib/a/deep:deep", "//lib/a1:a1", "//lib/a:a"};
    static const char *const needs_a[] = {"//lib/a:a", "//lib/a:a_test"};
    make_base(test);
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a", &g_set);
    buildgraph_add_users(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, users_a, 7u));
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a/deep", &g_set);
    buildgraph_add_users(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, users_deep, 3u));
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a1", &g_set);
    buildgraph_add_needs(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, needs_a1, 4u));
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a", &g_set);
    buildgraph_add_needs(&g_graph, &g_set);
    CHECK(test, buildgraph_kit_only_labels(&g_graph, &g_set, needs_a, 2u));
}

static void t_the_package_of_a_file(ctest_t *test) {
    make_base(test);
    CHECK_EQ_U64(test, buildgraph_package_of(&g_graph, core_str_from_cstr("lib/a/deep/none.c")),
                 buildgraph_kit_package(&g_graph, "lib/a/deep"));
    CHECK_EQ_U64(test, buildgraph_package_of(&g_graph, core_str_from_cstr("lib/a/README.md")),
                 buildgraph_kit_package(&g_graph, "lib/a"));
    CHECK_EQ_U64(test, buildgraph_package_of(&g_graph, core_str_from_cstr("lib/x/y.c")), BUILDGRAPH_NONE);
    CHECK_EQ_U64(test, buildgraph_package_of(&g_graph, core_str_from_cstr("README.md")), BUILDGRAPH_NONE);
    CHECK_EQ_U64(test, buildgraph_package_of(&g_graph, core_str_from_cstr("BUCK")), BUILDGRAPH_NONE);
    buildgraph_kit_set(&g_tree, "BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\")\n"
                       "c_binary(name = \"x\", srcs = [\"m.c\"], deps = [])\n");
    buildgraph_kit_set(&g_tree, "m.c", "int main(void) { return 0; }\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, buildgraph_package_of(&g_next, core_str_from_cstr("m.c")), buildgraph_kit_package(&g_next, ""));
    CHECK(test, buildgraph_kit_same_label(&g_next, buildgraph_kit_target(&g_next, "", "x"), "//:x"));
}

typedef struct touched_case {
    const buildgraph *graph;
    bool expected;
    const char *const *labels;
    uint32_t count;
} touched_case;

static void check_touched(ctest_t *test, const char *path, const touched_case *want) {
    buildgraph_start(&g_set);
    CHECK_EQ_U64(test, buildgraph_add_touched(want->graph, core_str_from_cstr(path), &g_set), want->expected);
    CHECK(test, buildgraph_kit_only_labels(want->graph, &g_set, want->labels, want->count));
}

static void t_what_a_file_touches(ctest_t *test) {
    static const char *const header_a[] = {"//lib/a-b:b", "//lib/a-b:b_fuzz", "//lib/a-b:b_test", "//lib/a/deep:deep",
                                           "//lib/a:a", "//lib/a:a_test"};
    static const char *const only_b[] = {"//lib/a-b:b"};
    static const char *const only_words[] = {"//lib/a/deep:words"};
    static const char *const only_a1[] = {"//lib/a1:a1"};
    static const char *const gone_b[] = {"//lib/a-b:b", "//lib/a-b:b_fuzz", "//lib/a-b:b_test"};
    make_base(test);
    check_touched(test, "lib/a/a.h", &(touched_case){&g_graph, true, header_a, 6u});
    check_touched(test, "lib/a-b/src/more.c", &(touched_case){&g_graph, true, only_b, 1u});
    check_touched(test, "lib/a/deep/words.txt", &(touched_case){&g_graph, true, only_words, 1u});
    check_touched(test, "lib/a/README.md", &(touched_case){&g_graph, true, NULL, 0u});
    check_touched(test, "README.md", &(touched_case){&g_graph, true, NULL, 0u});
    check_touched(test, "lib/a1/BUCK", &(touched_case){&g_graph, true, only_a1, 1u});
    check_touched(test, "lib/a-b/gone.c", &(touched_case){&g_graph, true, gone_b, 3u});
    check_touched(test, "x.c", &(touched_case){&g_graph, false, NULL, 0u});
    buildgraph_kit_set(&g_tree, "lib/a/hidden.h", "\n");
    buildgraph_kit_set(&g_tree, "lib/a1/main.c", "#include \"lib/a/hidden.h\"\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    check_touched(test, "lib/a/hidden.h", &(touched_case){&g_next, true, only_a1, 1u});
}

static void t_a_target_without_a_test_is_seen(ctest_t *test) {
    buildgraph_list list = {0};
    make_base(test);
    CHECK(test, ask_required(&g_graph, NULL, &list));
    CHECK_EQ_U64(test, list.name_count, 8u);
    CHECK_EQ_U64(test, list.pairs[0], 7u);
    CHECK_EQ_U64(test, list.pairs[1], 7u);
    CHECK_EQ_U64(test, list.pairs[2], 1u);
    CHECK_EQ_U64(test, list.outside_count, 1u);
    CHECK(test, core_str_starts_with(core_buf_str(&g_outside_buf), core_str_from_cstr("//lib/a-b:b_fuzz")));
    CHECK(test, buildgraph_kit_same_digest(&list.digest,
                                           "f2b2b1502894240eeef67921eb4dd2697e010ff2da7fa0d8e482577427211f70"));
}

static void t_the_folders_and_their_parents_are_required(ctest_t *test) {
    buildgraph_list list = {0};
    make_base(test);
    buildgraph_start(&g_set);
    buildgraph_kit_add_package(&g_graph, "lib/a", &g_set);
    CHECK(test, ask_required(&g_graph, &g_set, &list));
    CHECK_EQ_U64(test, list.name_count, 2u);
    CHECK_EQ_U64(test, list.pairs[0], 2u);
    CHECK_EQ_U64(test, list.pairs[1], 2u);
    CHECK_EQ_U64(test, list.pairs[2], 0u);
    CHECK(test, buildgraph_kit_digest_starts(&list.digest, "94edbefe35ab1b77"));
    buildgraph_add_parents(&g_graph, &g_set);
    CHECK(test, ask_required(&g_graph, &g_set, &list));
    CHECK_EQ_U64(test, list.name_count, 5u);
    CHECK_EQ_U64(test, list.pairs[0], 4u);
    CHECK_EQ_U64(test, list.pairs[1], 4u);
    CHECK_EQ_U64(test, list.pairs[2], 1u);
    CHECK(test, buildgraph_kit_digest_starts(&list.digest, "813840137d92f8a2"));
}

static void t_a_new_test_is_required_at_once(ctest_t *test) {
    buildgraph_list list = {0};
    buildgraph_answer answer;
    make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"a\", srcs = [\"src/a.c\"], headers = [\"a.h\"])\n"
                       "c_test(name = \"a_test\", srcs = [\"tests/a_test.c\"], deps = [\":a\"])\n"
                       "c_test(name = \"a_new_test\", srcs = [\"tests/a_new_test.c\"], deps = [\":a\"])\n");
    buildgraph_kit_set(&g_tree, "lib/a/tests/a_new_test.c", "\n");
    answer = buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work);
    CHECK_EQ_U64(test, answer.code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, answer.read, 2u);
    CHECK(test, ask_required(&g_next, NULL, &list));
    CHECK_EQ_U64(test, list.name_count, 9u);
    CHECK_EQ_U64(test, list.pairs[0], 8u);
    CHECK_EQ_U64(test, list.pairs[1], 8u);
    CHECK_EQ_U64(test, list.pairs[2], 1u);
    CHECK(test, buildgraph_kit_same_digest(&list.digest,
                                           "78154739ef7ff477c6cfe727785f78b359b1bcd1e5812a88bbd5e09879485e05"));
}

CTEST_SUITE("buildgraph_ask",
            {"the_parents_of_a_package", t_the_parents_of_a_package},
            {"all_users_and_all_needs", t_all_users_and_all_needs},
            {"the_package_of_a_file", t_the_package_of_a_file},
            {"what_a_file_touches", t_what_a_file_touches},
            {"a_target_without_a_test_is_seen", t_a_target_without_a_test_is_seen},
            {"the_folders_and_their_parents_are_required", t_the_folders_and_their_parents_are_required},
            {"a_new_test_is_required_at_once", t_a_new_test_is_required_at_once})
