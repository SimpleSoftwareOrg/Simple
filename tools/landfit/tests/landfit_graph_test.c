#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/landfit/landfit.h"

static landfit_graph g_graph;
static landfit_folder_set g_undone;
static landfit_folder_set g_changed;
static bool g_marked[LANDFIT_PACKAGES];

static const char g_buck_base[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
    "c_library(name = \"base\", srcs = [\"base.c\"])\n";

static const char g_buck_mid[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
    "c_library(name = \"mid\", srcs = [\"mid.c\"], deps = [\"//lib/base:base\"])\n";

static const char g_buck_top[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
    "c_library(name = \"top\", srcs = [\"top.c\"], exported_deps = [\"//lib/mid:mid\"])\n";

static const char g_buck_other[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
    "c_library(name = \"other\", srcs = [\"other.c\"])\n";

static void finds_direct_and_transitive_users(ctest_t *test) {
    landfit_graph_reset(&g_graph);
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/base"), core_str_from_cstr(g_buck_base)));
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/mid"), core_str_from_cstr(g_buck_mid)));
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/top"), core_str_from_cstr(g_buck_top)));
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/other"), core_str_from_cstr(g_buck_other)));
    memset(&g_undone, 0, sizeof g_undone);
    CHECK(test, landfit_folder_add(&g_undone, core_str_from_cstr("lib/base")));
    CHECK(test, landfit_graph_mark_users(&g_graph, &g_undone, g_marked));
    memset(&g_changed, 0, sizeof g_changed);
    CHECK(test, landfit_folder_add(&g_changed, core_str_from_cstr("lib/other")));
    CHECK_EQ_U64(test, landfit_graph_classify(&g_graph, &g_undone, &g_changed, g_marked), LANDORDER_BUILT_ON_NOTHING);
    memset(&g_changed, 0, sizeof g_changed);
    CHECK(test, landfit_folder_add(&g_changed, core_str_from_cstr("lib/top")));
    CHECK_EQ_U64(test, landfit_graph_classify(&g_graph, &g_undone, &g_changed, g_marked),
                 LANDORDER_BUILT_ON_FOLDERS_THAT_USE_THEM);
    memset(&g_changed, 0, sizeof g_changed);
    CHECK(test, landfit_folder_add(&g_changed, core_str_from_cstr("lib/base")));
    CHECK_EQ_U64(test, landfit_graph_classify(&g_graph, &g_undone, &g_changed, g_marked),
                 LANDORDER_BUILT_ON_SAME_FOLDERS);
}

static void unparseable_buck_is_not_known(ctest_t *test) {
    landfit_graph_reset(&g_graph);
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/base"), core_str_from_cstr(g_buck_base)));
    CHECK(test, !landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/bad"), core_str_from_cstr("def nope():\n")));
    memset(&g_undone, 0, sizeof g_undone);
    CHECK(test, landfit_folder_add(&g_undone, core_str_from_cstr("lib/base")));
    CHECK(test, !landfit_graph_mark_users(&g_graph, &g_undone, g_marked));
    memset(&g_changed, 0, sizeof g_changed);
    CHECK(test, landfit_folder_add(&g_changed, core_str_from_cstr("lib/other")));
    CHECK_EQ_U64(test, landfit_graph_classify(&g_graph, &g_undone, &g_changed, g_marked),
                 LANDORDER_BUILT_ON_NOT_KNOWN);
}

static void handles_cycle_without_looping(ctest_t *test) {
    static const char first[] =
        "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
        "c_library(name = \"one\", srcs = [\"a.c\"], deps = [\"//lib/two:two\"])\n";
    static const char second[] =
        "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
        "c_library(name = \"two\", srcs = [\"b.c\"], deps = [\"//lib/one:one\"])\n";
    landfit_graph_reset(&g_graph);
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/one"), core_str_from_cstr(first)));
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("lib/two"), core_str_from_cstr(second)));
    memset(&g_undone, 0, sizeof g_undone);
    CHECK(test, landfit_folder_add(&g_undone, core_str_from_cstr("lib/one")));
    CHECK(test, landfit_graph_mark_users(&g_graph, &g_undone, g_marked));
    memset(&g_changed, 0, sizeof g_changed);
    CHECK(test, landfit_folder_add(&g_changed, core_str_from_cstr("lib/two")));
    CHECK_EQ_U64(test, landfit_graph_classify(&g_graph, &g_undone, &g_changed, g_marked),
                 LANDORDER_BUILT_ON_FOLDERS_THAT_USE_THEM);
}

static char g_wide_buck[65536];

static core_str_t build_wide_buck(uint32_t count) {
    int head = snprintf(g_wide_buck, sizeof g_wide_buck,
                        "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                        "c_library(name = \"wide\", srcs = [\"w.c\"], deps = [");
    size_t used = (size_t)head;
    for (uint32_t index = 0u; index < count; index++) {
        int piece = snprintf(g_wide_buck + used, sizeof g_wide_buck - used, "\"//into/t%03u:t\", ", index);
        used += (size_t)piece;
    }
    int tail = snprintf(g_wide_buck + used, sizeof g_wide_buck - used, "])\n");
    return (core_str_t){g_wide_buck, used + (size_t)tail};
}

static void uses_at_the_limit_are_known_and_one_more_is_not(ctest_t *test) {
    enum { WIDE = 256 };
    char name[16];
    core_str_t text = build_wide_buck(WIDE);
    landfit_graph_reset(&g_graph);
    for (uint32_t index = 0u; index < LANDFIT_EDGES / WIDE; index++) {
        (void)snprintf(name, sizeof name, "from/f%03u", index);
        CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr(name), text));
    }
    CHECK_EQ_U64(test, g_graph.edge_count, LANDFIT_EDGES);
    CHECK(test, landfit_graph_add_buck(&g_graph, core_str_from_cstr("from/f000"), core_str_from_cstr(g_buck_other)));
    CHECK(test, !landfit_graph_add_buck(&g_graph, core_str_from_cstr("from/last"), build_wide_buck(1u)));
    CHECK_EQ_U64(test, g_graph.edge_count, LANDFIT_EDGES);
    CHECK(test, !g_graph.complete);
}

CTEST_SUITE("landfit_graph",
            {"finds_direct_and_transitive_users", finds_direct_and_transitive_users},
            {"unparseable_buck_is_not_known", unparseable_buck_is_not_known},
            {"handles_cycle_without_looping", handles_cycle_without_looping},
            {"uses_at_the_limit_are_known_and_one_more_is_not", uses_at_the_limit_are_known_and_one_more_is_not})
