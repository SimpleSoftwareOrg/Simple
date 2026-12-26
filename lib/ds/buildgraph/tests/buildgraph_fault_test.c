#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/buildgraph/tests/buildgraph_kit.h"

static buildgraph_kit_tree g_tree;
static buildgraph g_graph;
static buildgraph g_next;
static buildgraph_work g_work;

static void make_base(ctest_t *test) {
    buildgraph_kit_base(&g_tree);
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
}

static uint32_t unsure_of(const buildgraph *graph, const char *package, const char *name) {
    return graph->targets[buildgraph_kit_target(graph, package, name)].unsure;
}

static void t_a_cycle_is_named(ctest_t *test) {
    static const char *const ring[] = {"//lib/a-b:b", "//lib/a:a", "//lib/a/deep:deep"};
    static const char *const self_ring[] = {"//lib/a:a"};
    make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"a\", srcs = [\"src/a.c\"], headers = [\"a.h\"], deps = [\"//lib/a/deep\"])\n"
                       "c_test(name = \"a_test\", srcs = [\"tests/a_test.c\"], deps = [\":a\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK(test, buildgraph_kit_same_circle(&g_next, ring, 3u));
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a/deep", "words"), BUILDGRAPH_SURE);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a1", "a1"), BUILDGRAPH_IN_CIRCLE);
    buildgraph_kit_set(&g_tree, "lib/a/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"a\", srcs = [\"src/a.c\"], headers = [\"a.h\"], deps = [\":a\"])\n"
                       "c_test(name = \"a_test\", srcs = [\"tests/a_test.c\"], deps = [\":a\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK(test, buildgraph_kit_same_circle(&g_next, self_ring, 1u));
}

static void check_missing_a1(ctest_t *test, const buildgraph *graph) {
    buildgraph_fault faults[4];
    uint32_t target_a1 = buildgraph_kit_target(graph, "lib/a1", "a1");
    uint32_t count = buildgraph_faults(graph, faults, 4u);
    CHECK_EQ_U64(test, count, 1u);
    CHECK_EQ_U64(test, faults[0].wrong, BUILDGRAPH_NO_TARGET);
    CHECK_EQ_U64(test, faults[0].target, target_a1);
    CHECK_EQ_U64(test, faults[0].row, 0u);
    CHECK_EQ_U64(test, graph->targets[target_a1].unsure, BUILDGRAPH_NAME_MISSING);
    CHECK(test, buildgraph_kit_zero_digest(&graph->targets[target_a1].digest));
}

static void t_a_dep_that_is_not_there_is_named(ctest_t *test) {
    buildgraph_fault faults[4];
    uint32_t use_name;
    make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a1/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_binary(name = \"a1\", srcs = [\"main.c\"], deps = [\"//lib/a/dip\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    check_missing_a1(test, &g_next);
    (void)buildgraph_faults(&g_next, faults, 4u);
    use_name = g_next.uses[g_next.targets[faults[0].target].first_use + faults[0].row].name;
    CHECK(test, core_str_eq(buildgraph_text(&g_next, use_name), core_str_from_cstr("dip")));
    make_base(test);
    CHECK(test, buildgraph_kit_drop(&g_tree, "lib/a/deep/BUCK"));
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    check_missing_a1(test, &g_next);
    CHECK_EQ_U64(test, g_next.files[buildgraph_file_at(&g_next, core_str_from_cstr("lib/a/deep/deep.c"))].package,
                 buildgraph_kit_package(&g_next, "lib/a"));
}

static void t_a_file_that_is_not_there(ctest_t *test) {
    buildgraph_fault faults[4];
    make_base(test);
    CHECK(test, buildgraph_kit_drop(&g_tree, "lib/a/src/a.c"));
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, buildgraph_faults(&g_next, faults, 4u), 1u);
    CHECK_EQ_U64(test, faults[0].wrong, BUILDGRAPH_NO_FILE);
    CHECK_EQ_U64(test, faults[0].target, buildgraph_kit_target(&g_next, "lib/a", "a"));
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a", "a"), BUILDGRAPH_NAME_MISSING);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a", "a_test"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b_fuzz"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b_test"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a/deep", "deep"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a1", "a1"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a/deep", "words"), BUILDGRAPH_SURE);
}

static void t_an_unsafe_text_is_never_the_same(ctest_t *test) {
    make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a-b/b.h", "#include WHAT\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b"), BUILDGRAPH_UNSAFE_FILE);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b_fuzz"), BUILDGRAPH_UNSAFE_FILE | BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b_test"), BUILDGRAPH_UNSAFE_FILE | BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a/deep", "deep"), BUILDGRAPH_UNSAFE_FILE | BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a1", "a1"), BUILDGRAPH_UNSURE_BELOW);
    make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a-b/src/more.c", "const char *time = __DATE__;\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b"), BUILDGRAPH_UNSAFE_FILE);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b_fuzz"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a-b", "b_test"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a/deep", "deep"), BUILDGRAPH_UNSURE_BELOW);
    CHECK_EQ_U64(test, unsure_of(&g_next, "lib/a1", "a1"), BUILDGRAPH_UNSURE_BELOW);
}

static void t_another_cell_is_no_fault(ctest_t *test) {
    uint32_t target_a1;
    make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a1/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_binary(name = \"a1\", srcs = [\"main.c\"], deps = [\"gate//ctest:perf\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    target_a1 = buildgraph_kit_target(&g_next, "lib/a1", "a1");
    CHECK_EQ_U64(test, buildgraph_faults(&g_next, NULL, 0u), 0u);
    CHECK_EQ_U64(test, g_next.uses[g_next.targets[target_a1].first_use].target, BUILDGRAPH_NONE);
}

CTEST_SUITE("buildgraph_fault",
            {"a_cycle_is_named", t_a_cycle_is_named},
            {"a_dep_that_is_not_there_is_named", t_a_dep_that_is_not_there_is_named},
            {"a_file_that_is_not_there", t_a_file_that_is_not_there},
            {"an_unsafe_text_is_never_the_same", t_an_unsafe_text_is_never_the_same},
            {"another_cell_is_no_fault", t_another_cell_is_no_fault})
