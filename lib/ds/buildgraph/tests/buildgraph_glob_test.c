#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/buildgraph/src/buildgraph_internal.h"
#include "lib/ds/buildgraph/tests/buildgraph_kit.h"

static buildgraph_kit_tree g_tree;
static buildgraph g_graph;
static buildgraph_work g_work;

static bool fits_cstr(const char *pattern, const char *name) {
    return buildgraph_fits(core_str_from_cstr(pattern), core_str_from_cstr(name));
}

static void t_patterns_match_one_part(ctest_t *test) {
    static const char *const yes[][2] = {{"src/*.c", "src/a.c"}, {"*", "a"}, {"*", ""}, {"a*b*c", "aXbYbc"},
                                         {"a", "a"}, {"*/*.c", "x/y.c"}, {"a**", "a"}};
    static const char *const no[][2] = {{"src/*.c", "src/x/a.c"}, {"src/*.c", "src/.a.c"}, {"src/*.c", "src/.c"},
                                        {"a*b*c", "aXbYcd"}, {"*.c", "a.cc"}, {"a", "ab"}};
    for (uint32_t index = 0; index < 7u; index++) CHECK(test, fits_cstr(yes[index][0], yes[index][1]));
    for (uint32_t index = 0; index < 6u; index++) CHECK(test, !fits_cstr(no[index][0], no[index][1]));
}

static void t_bad_glob_and_exclude(ctest_t *test) {
    static const char *const only_header[] = {"lib/a-b/b.h"};
    static const char *const excluded[] = {"lib/a-b/src/b.c", "lib/a-b/b.h"};
    buildgraph_fault faults[4];
    uint32_t target_b;
    buildgraph_kit_base(&g_tree);
    buildgraph_kit_set(&g_tree, "lib/a-b/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"b\", srcs = glob([\"**/*.c\"]), headers = [\"b.h\"], exported_deps = [\"//lib/a\"])\n"
                       "c_test(name = \"b_test\", srcs = [\"tests/b_test.c\"], deps = [\":b\"])\n"
                       "c_fuzz(name = \"b_fuzz\", srcs = [\"tests/b_fuzz.c\"], deps = [\":b\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    target_b = buildgraph_kit_target(&g_graph, "lib/a-b", "b");
    CHECK_EQ_U64(test, buildgraph_faults(&g_graph, faults, 4u), 1u);
    CHECK_EQ_U64(test, faults[0].wrong, BUILDGRAPH_BAD_GLOB);
    CHECK_EQ_U64(test, faults[0].target, target_b);
    CHECK_EQ_U64(test, g_graph.targets[target_b].unsure, BUILDGRAPH_NAME_MISSING);
    CHECK(test, buildgraph_kit_owns_only(&g_graph, target_b, only_header, 1u));
    buildgraph_kit_set(&g_tree, "lib/a-b/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"b\", srcs = glob([\"src/*.c\"], exclude = [\"src/m*.c\"]), headers = [\"b.h\"], exported_deps = [\"//lib/a\"])\n"
                       "c_test(name = \"b_test\", srcs = [\"tests/b_test.c\"], deps = [\":b\"])\n"
                       "c_fuzz(name = \"b_fuzz\", srcs = [\"tests/b_fuzz.c\"], deps = [\":b\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    target_b = buildgraph_kit_target(&g_graph, "lib/a-b", "b");
    CHECK_EQ_U64(test, buildgraph_faults(&g_graph, faults, 4u), 0u);
    CHECK(test, buildgraph_kit_owns_only(&g_graph, target_b, excluded, 2u));
}

static void t_a_glob_skips_a_package_below(ctest_t *test) {
    static const char *const owns_a[] = {"lib/a/src/plain/two.c", "lib/a/a.h"};
    buildgraph_kit_base(&g_tree);
    buildgraph_kit_set(&g_tree, "lib/a/src/deep/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                       "c_library(name = \"sub\", srcs = [\"sub.c\"])\n");
    buildgraph_kit_set(&g_tree, "lib/a/src/deep/sub.c", "\n");
    buildgraph_kit_set(&g_tree, "lib/a/src/inner/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                       "c_library(name = \"inner\", srcs = [\"one.c\"])\n");
    buildgraph_kit_set(&g_tree, "lib/a/src/inner/one.c", "\n");
    buildgraph_kit_set(&g_tree, "lib/a/src/plain/two.c", "\n");
    buildgraph_kit_set(&g_tree, "lib/a/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"a\", srcs = glob([\"src/*/*.c\"]), headers = [\"a.h\"])\n"
                       "c_test(name = \"a_test\", srcs = [\"tests/a_test.c\"], deps = [\":a\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK(test, buildgraph_kit_owns_only(&g_graph, buildgraph_kit_target(&g_graph, "lib/a", "a"), owns_a, 2u));
}

CTEST_SUITE("buildgraph_glob",
            {"patterns_match_one_part", t_patterns_match_one_part},
            {"bad_glob_and_exclude", t_bad_glob_and_exclude},
            {"a_glob_skips_a_package_below", t_a_glob_skips_a_package_below})
