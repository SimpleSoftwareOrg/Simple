#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/rulesteps/tests/rulesteps_kit.h"

static rulesteps_kit_tree g_tree;
static buildgraph g_graph;
static buildgraph_work g_graph_work;
static buildgraph_set g_set;
static rulesteps g_steps;
static rulesteps_work g_work;
static rulesteps_words g_words;

static uint32_t target_of(const char *package, const char *name) {
    return buildgraph_target_at(&g_graph, core_str_from_cstr(package), core_str_from_cstr(name));
}

static void build_tree(ctest_t *test) {
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    rulesteps_kit_close(&g_graph, BUILDGRAPH_RELEASE, &g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, BUILDGRAPH_RELEASE), RULESTEPS_MADE);
}

typedef struct why_want {
    const char *package;
    const char *name;
    rulesteps_reason reason;
    const char *word;
} why_want;

static void check_reason(ctest_t *test, const why_want *want) {
    uint32_t target = target_of(want->package, want->name);
    CHECK(test, target != BUILDGRAPH_NONE);
    CHECK_EQ_U64(test, g_steps.why[target].reason, want->reason);
    CHECK(test, core_str_eq(g_steps.why[target].word, core_str_from_cstr(want->word)));
}

static void check_below(ctest_t *test, const char *package, const char *name, const char *below_label) {
    uint32_t target = target_of(package, name);
    CHECK(test, target != BUILDGRAPH_NONE);
    CHECK_EQ_U64(test, g_steps.why[target].reason, RULESTEPS_BELOW);
    CHECK_EQ_U64(test, g_steps.why[target].word.len, 0u);
    CHECK(test, rulesteps_kit_same_label(&g_graph, g_steps.why[target].below, below_label));
}

static void t_a_new_kind_of_rule_is_refused_by_name(ctest_t *test) {
    static const why_want want = {"app", "app", RULESTEPS_OTHER_KIND, "app"};
    buildgraph_answer answer;
    rulesteps_kit_base(&g_tree);
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    g_graph.targets[target_of("app", "app")].kind = BUCKREAD_KINDS;
    rulesteps_kit_close(&g_graph, BUILDGRAPH_RELEASE, &g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, BUILDGRAPH_RELEASE), RULESTEPS_MADE);
    check_reason(test, &want);
    CHECK_EQ_U64(test, g_steps.step_count, 18u);
    rulesteps_kit_set(&g_tree, "app/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_wasm\")\n"
                      "c_wasm(name = \"app\", srcs = [\"main.c\"])\n");
    answer = rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work);
    CHECK_EQ_U64(test, answer.code, BUILDGRAPH_BAD_PACKAGE);
    CHECK(test, core_str_eq(answer.said.word, core_str_from_cstr("c_wasm")));
}

static void check_chain_refusal(ctest_t *test, const char *buck, const char *word) {
    why_want want = {"lib/low", "low", RULESTEPS_OTHER_ARGUMENT, word};
    rulesteps_kit_base(&g_tree);
    rulesteps_kit_set(&g_tree, "lib/low/BUCK", buck);
    build_tree(test);
    check_reason(test, &want);
    check_below(test, "lib/low", "kit", "//lib/low:low");
    check_below(test, "lib/net", "net", "//lib/low:low");
    check_below(test, "lib/low", "low_test", "//lib/low:kit");
    check_below(test, "lib/low", "low_fuzz", "//lib/low:kit");
    check_below(test, "app", "app", "//lib/net:net");
    CHECK_EQ_U64(test, g_steps.step_count, 6u);
}

static void t_an_argument_we_do_not_know(ctest_t *test) {
    check_chain_refusal(test,
                        "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                        "c_library(name = \"low\", srcs = [\"src/low.c\", \"src/more.c\"], headers = [\"low.h\", \"src/inner.h\"], extra = [\"-O3\"])\n"
                        "c_library(name = \"kit\", srcs = [\"tests/kit.c\"], headers = [\"tests/kit.h\"], exported_deps = [\":low\"])\n"
                        "c_test(name = \"low_test\", srcs = [\"tests/low_test.c\"], deps = [\":kit\"])\n"
                        "c_fuzz(name = \"low_fuzz\", srcs = [\"tests/low_fuzz.c\"], deps = [\":kit\"])\n",
                        "extra");
    check_chain_refusal(test,
                        "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                        "c_library(name = \"low\", srcs = [\"src/low.c\", \"src/more.c\"], headers = [\"low.h\", \"src/inner.h\"], system_libs = [\"X11\"])\n"
                        "c_library(name = \"kit\", srcs = [\"tests/kit.c\"], headers = [\"tests/kit.h\"], exported_deps = [\":low\"])\n"
                        "c_test(name = \"low_test\", srcs = [\"tests/low_test.c\"], deps = [\":kit\"])\n"
                        "c_fuzz(name = \"low_fuzz\", srcs = [\"tests/low_fuzz.c\"], deps = [\":kit\"])\n",
                        "system_libs");
}

static void t_outside_and_missing(ctest_t *test) {
    static const why_want outside_want = {"app", "app", RULESTEPS_OUTSIDE, "tls_peer"};
    static const why_want faulty_want = {"app", "app", RULESTEPS_FAULTY, "app"};
    rulesteps_kit_base(&g_tree);
    rulesteps_kit_set(&g_tree, "app/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                      "c_binary(name = \"app\", srcs = [\"main.c\"], deps = [\"//lib/net\", \"gate//third_party/tls_peer:tls_peer\"])\n");
    build_tree(test);
    check_reason(test, &outside_want);
    CHECK_EQ_U64(test, g_steps.step_count, 18u);
    rulesteps_kit_set(&g_tree, "app/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                      "c_binary(name = \"app\", srcs = [\"main.c\"], deps = [\"//lib/net\", \"//lib/shap\"])\n");
    build_tree(test);
    check_reason(test, &faulty_want);
    CHECK_EQ_U64(test, g_steps.step_count, 18u);
}

static void t_refusals(ctest_t *test) {
    rulesteps_ask ask;
    rulesteps_kit_base(&g_tree);
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    buildgraph_start(&g_set);
    buildgraph_add(&g_set, target_of("app", "app"));
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, BUILDGRAPH_RELEASE), RULESTEPS_NOT_CLOSED);
    rulesteps_kit_close(&g_graph, BUILDGRAPH_RELEASE, &g_set);
    ask = (rulesteps_ask){&g_graph, &g_set, (buildgraph_mode)3, RULESTEPS_RUNS};
    CHECK_EQ_U64(test, rulesteps_make(&g_steps, &ask, &g_work), RULESTEPS_BAD_ASK);
    ask.mode = (buildgraph_mode)0;
    CHECK_EQ_U64(test, rulesteps_make(&g_steps, &ask, &g_work), RULESTEPS_BAD_ASK);
    ask = (rulesteps_ask){&g_graph, &g_set, BUILDGRAPH_RELEASE, 0u};
    CHECK_EQ_U64(test, rulesteps_make(&g_steps, &ask, &g_work), RULESTEPS_BAD_ASK);
    CHECK_EQ_U64(test, rulesteps_make(NULL, &ask, &g_work), RULESTEPS_BAD_ASK);
    buildgraph_start(&g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, BUILDGRAPH_RELEASE), RULESTEPS_MADE);
    CHECK_EQ_U64(test, g_steps.step_count, 0u);
    CHECK(test, !rulesteps_spell(&g_steps, 0u, &g_work, &g_words));
}

CTEST_SUITE("rulesteps_why_test",
    {"a_new_kind_of_rule_is_refused_by_name", t_a_new_kind_of_rule_is_refused_by_name},
    {"an_argument_we_do_not_know", t_an_argument_we_do_not_know},
    {"outside_and_missing", t_outside_and_missing},
    {"refusals", t_refusals}
)
