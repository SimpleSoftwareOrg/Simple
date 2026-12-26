#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/rulesteps/tests/rulesteps_gate.h"
#include "lib/ds/rulesteps/tests/rulesteps_kit.h"

static rulesteps_kit_tree g_tree;
static buildgraph g_graph;
static buildgraph_work g_graph_work;
static buildgraph_set g_set;
static rulesteps g_steps;
static rulesteps_work g_work;
static rulesteps_words g_words;

static uint32_t count_gate_flags(buildgraph_mode mode, rulesteps_kind kind) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < RULESTEPS_GATE_FLAGS; index++) {
        if (rulesteps_gate_flags[index].mode == mode && rulesteps_gate_flags[index].kind == kind) count++;
    }
    return count;
}

static void check_compile_flags(ctest_t *test, buildgraph_mode mode, uint32_t step) {
    uint32_t total = count_gate_flags(mode, RULESTEPS_COMPILE);
    uint32_t dash_c;
    uint32_t cursor;
    CHECK(test, rulesteps_spell(&g_steps, step, &g_work, &g_words));
    dash_c = rulesteps_kit_find_arg(&g_words, "-c");
    CHECK(test, dash_c != UINT32_MAX && dash_c >= total);
    cursor = dash_c - total;
    CHECK(test, cursor > 0u && core_str_eq(g_words.arguments[cursor - 1u], core_str_from_cstr("out/made")));
    for (uint32_t index = 0u; index < RULESTEPS_GATE_FLAGS; index++) {
        const rulesteps_gate_flag *row = &rulesteps_gate_flags[index];
        if (row->mode != mode || row->kind != RULESTEPS_COMPILE) continue;
        CHECK(test, core_str_eq(g_words.arguments[cursor++], core_str_from_cstr(row->text)));
    }
    CHECK_EQ_U64(test, cursor, dash_c);
}

static bool object_at(const rulesteps_words *words, uint32_t index) {
    core_str_t word;
    if (index >= words->argument_count) return false;
    word = words->arguments[index];
    if (word.len < 2u) return false;
    return core_str_eq((core_str_t){word.ptr + word.len - 2u, 2u}, core_str_from_cstr(".o"));
}

static void check_link_flags(ctest_t *test, buildgraph_mode mode, uint32_t step) {
    uint32_t dash_o;
    uint32_t cursor;
    CHECK(test, rulesteps_spell(&g_steps, step, &g_work, &g_words));
    dash_o = rulesteps_kit_find_arg(&g_words, "-o");
    CHECK(test, dash_o != UINT32_MAX && dash_o + 2u <= g_words.argument_count);
    cursor = dash_o + 2u;
    for (uint32_t index = 0u; index < RULESTEPS_GATE_FLAGS; index++) {
        const rulesteps_gate_flag *row = &rulesteps_gate_flags[index];
        if (row->mode != mode || row->kind != RULESTEPS_LINK) continue;
        CHECK(test, cursor < g_words.argument_count);
        CHECK(test, core_str_eq(g_words.arguments[cursor++], core_str_from_cstr(row->text)));
    }
    CHECK(test, object_at(&g_words, cursor));
}

static void check_mode(ctest_t *test, buildgraph_mode mode, uint32_t compile_step, uint32_t link_step) {
    rulesteps_kit_base(&g_tree);
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    rulesteps_kit_close(&g_graph, mode, &g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, mode), RULESTEPS_MADE);
    check_compile_flags(test, mode, compile_step);
    check_link_flags(test, mode, link_step);
}

static void t_every_flag_of_the_gate_is_there(ctest_t *test) {
    check_mode(test, BUILDGRAPH_RELEASE, 3u, 4u);
    check_mode(test, BUILDGRAPH_SANITIZER, 3u, 4u);
    check_mode(test, BUILDGRAPH_FUZZ, 0u, 6u);
}

CTEST_SUITE("rulesteps_flags_test",
    {"every_flag_of_the_gate_is_there", t_every_flag_of_the_gate_is_there}
)
