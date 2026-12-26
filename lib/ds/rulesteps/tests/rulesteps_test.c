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
static char g_text[65536];
static core_buf_t g_out;

static void build_base(ctest_t *test, buildgraph_mode mode) {
    rulesteps_kit_base(&g_tree);
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    rulesteps_kit_close(&g_graph, mode, &g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, mode), RULESTEPS_MADE);
}

typedef struct golden_want {
    buildgraph_mode mode;
    uint32_t steps;
    uint32_t befores;
    uint32_t bytes;
    const char *hex;
} golden_want;

static void check_golden(ctest_t *test, const golden_want *want) {
    char hex[65];
    build_base(test, want->mode);
    CHECK_EQ_U64(test, g_steps.step_count, want->steps);
    CHECK_EQ_U64(test, g_steps.before_count, want->befores);
    CHECK(test, core_buf_init(&g_out, g_text, sizeof g_text));
    CHECK(test, rulesteps_kit_print(&g_steps, &g_work, &g_words, &g_out));
    CHECK_EQ_U64(test, core_buf_len(&g_out), want->bytes);
    rulesteps_kit_sha256(core_buf_str(&g_out), hex);
    CHECK_EQ_STR(test, hex, want->hex);
}

static void t_the_steps_of_a_small_tree(ctest_t *test) {
    static const golden_want release = {BUILDGRAPH_RELEASE, 20u, 19u, 25590u,
                                        "5d45a350cdbf529cf7f2be047c32269934e8acf8fb18d553c98072c7565123d3"};
    static const golden_want san = {BUILDGRAPH_SANITIZER, 20u, 19u, 26638u,
                                    "6aa0869a9053e8d33b0e79546a92a7f5b30b3f5ed21978f1861456b7f218346a"};
    static const golden_want fuzz = {BUILDGRAPH_FUZZ, 7u, 6u, 11507u,
                                     "37507039995567cec2a01f7c4b10ae09da37d6efcfc4697163a55b597de0696f"};
    check_golden(test, &release);
    check_golden(test, &san);
    check_golden(test, &fuzz);
}

static void check_tail(ctest_t *test, uint32_t step, const char *const *tail, uint32_t count) {
    uint32_t start;
    CHECK(test, rulesteps_spell(&g_steps, step, &g_work, &g_words));
    CHECK(test, g_words.argument_count >= count);
    start = g_words.argument_count - count;
    for (uint32_t index = 0u; index < count; index++) {
        CHECK(test, core_str_eq(g_words.arguments[start + index], core_str_from_cstr(tail[index])));
    }
}

static void check_befores(ctest_t *test, uint32_t step, const uint32_t *want, uint32_t count) {
    const rulesteps_step *row = &g_steps.steps[step];
    CHECK_EQ_U64(test, row->before_count, count);
    for (uint32_t index = 0u; index < count; index++) {
        CHECK_EQ_U64(test, g_steps.befores[row->first_before + index], want[index]);
    }
}

static void check_app_order(ctest_t *test) {
    static const char *const app_tail[] = {
        "out/release/app/__app__/main.c.o",
        "out/release/lib/net/__net__/libnet.a",
        "out/release/lib/low/__low__/liblow.a",
        "-lpthread",
        "out/release/lib/words/__words__/libwords.a",
        "out/given/mbedtls/release/libmbedtls.a"
    };
    static const uint32_t app_befores[] = {3u, 13u, 9u, 19u};
    uint32_t shape = buildgraph_target_at(&g_graph, core_str_from_cstr("lib/shape"), core_str_from_cstr("shape"));
    check_tail(test, 4u, app_tail, 6u);
    check_befores(test, 4u, app_befores, 4u);
    CHECK(test, g_steps.first[shape] == BUILDGRAPH_NONE);
    CHECK(test, g_steps.last[shape] == BUILDGRAPH_NONE);
}

static void t_the_libraries_stand_in_order(ctest_t *test) {
    static const char *const test_tail[] = {
        "out/release/lib/low/__low_test__/tests/low_test.c.o",
        "out/release/lib/low/__kit__/libkit.a",
        "out/release/lib/low/__low__/liblow.a",
        "-lpthread",
        "out/release/gate/ctest/__ctest__/libctest.a"
    };
    static const uint32_t test_befores[] = {10u, 6u, 9u, 2u};
    build_base(test, BUILDGRAPH_RELEASE);
    check_app_order(test);
    check_tail(test, 11u, test_tail, 5u);
    check_befores(test, 11u, test_befores, 4u);
}

static void make_walk_tree(void) {
    rulesteps_kit_clear(&g_tree);
    rulesteps_kit_set(&g_tree, "lib/a/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                      "c_library(name = \"a\", srcs = [\"a.c\"], deps = [\"//lib/c\"])\n");
    rulesteps_kit_set(&g_tree, "lib/a/a.c", "\n");
    rulesteps_kit_set(&g_tree, "lib/b/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                      "c_library(name = \"b\", srcs = [\"b.c\"])\n");
    rulesteps_kit_set(&g_tree, "lib/b/b.c", "\n");
    rulesteps_kit_set(&g_tree, "lib/c/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                      "c_library(name = \"c\", srcs = [\"c.c\"])\n");
    rulesteps_kit_set(&g_tree, "lib/c/c.c", "\n");
    rulesteps_kit_set(&g_tree, "app/BUCK",
                      "load(\"@gate//rules:c.bzl\", \"c_binary\")\n"
                      "c_binary(name = \"t\", srcs = [\"t.c\"], deps = [\"//lib/a\", \"//lib/b\", \"//lib/c\"])\n");
    rulesteps_kit_set(&g_tree, "app/t.c", "\n");
}

static void t_the_walk_is_that_of_the_build_tool(ctest_t *test) {
    static const char *const order[] = {
        "out/release/lib/a/__a__/liba.a",
        "out/release/lib/b/__b__/libb.a",
        "out/release/lib/c/__c__/libc.a"
    };
    uint32_t link_step;
    make_walk_tree();
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    rulesteps_kit_close(&g_graph, BUILDGRAPH_RELEASE, &g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, BUILDGRAPH_RELEASE), RULESTEPS_MADE);
    link_step = rulesteps_kit_step_of(&g_steps, RULESTEPS_LINK, "//app:t");
    check_tail(test, link_step, order, 3u);
}

static void check_hidden_pair(ctest_t *test, const char *first, const char *second) {
    CHECK_EQ_U64(test, rulesteps_hidden(&g_steps, 3u, &g_work), 2u);
    CHECK(test, core_str_eq(buildgraph_text(&g_graph, g_graph.files[g_work.hidden[0]].path),
                            core_str_from_cstr(first)));
    CHECK(test, core_str_eq(buildgraph_text(&g_graph, g_graph.files[g_work.hidden[1]].path),
                            core_str_from_cstr(second)));
}

static void t_a_header_that_is_not_declared(ctest_t *test) {
    build_base(test, BUILDGRAPH_RELEASE);
    CHECK(test, rulesteps_spell(&g_steps, 3u, &g_work, &g_words));
    CHECK_EQ_U64(test, g_words.input_count, 2u);
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "app/main.c"));
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "lib/net/net.h"));
    CHECK_EQ_U64(test, rulesteps_hidden(&g_steps, 3u, &g_work), 1u);
    CHECK(test, core_str_eq(buildgraph_text(&g_graph, g_graph.files[g_work.hidden[0]].path),
                            core_str_from_cstr("lib/low/low.h")));
    rulesteps_kit_set(&g_tree, "app/main.c", "#include \"lib/low/src/inner.h\"\n#include \"lib/low/tests/kit.h\"\n");
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    rulesteps_kit_close(&g_graph, BUILDGRAPH_RELEASE, &g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, BUILDGRAPH_RELEASE), RULESTEPS_MADE);
    CHECK(test, rulesteps_spell(&g_steps, 3u, &g_work, &g_words));
    CHECK_EQ_U64(test, g_words.input_count, 1u);
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "app/main.c"));
    check_hidden_pair(test, "lib/low/src/inner.h", "lib/low/tests/kit.h");
}

static void t_a_made_header_is_a_step_before(ctest_t *test) {
    static const uint32_t want_before[] = {17u};
    build_base(test, BUILDGRAPH_RELEASE);
    CHECK(test, rulesteps_spell(&g_steps, 12u, &g_work, &g_words));
    CHECK_EQ_U64(test, g_words.argument_count, 51u);
    CHECK_EQ_U64(test, g_words.input_count, 4u);
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "lib/net/net.c"));
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "lib/net/net.h"));
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "out/made/lib/words/words.h"));
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "out/given/mbedtls/include"));
    check_befores(test, 12u, want_before, 1u);
}

static void t_an_unsafe_text_gets_all_it_sees(ctest_t *test) {
    rulesteps_kit_base(&g_tree);
    rulesteps_kit_set(&g_tree, "app/main.c", "#include WHAT\n");
    CHECK_EQ_U64(test, rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code, BUILDGRAPH_MADE);
    rulesteps_kit_close(&g_graph, BUILDGRAPH_RELEASE, &g_set);
    CHECK_EQ_U64(test, rulesteps_kit_steps(&g_steps, &g_graph, &g_set, BUILDGRAPH_RELEASE), RULESTEPS_MADE);
    CHECK(test, rulesteps_spell(&g_steps, 3u, &g_work, &g_words));
    CHECK_EQ_U64(test, g_words.input_count, 3u);
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "app/main.c"));
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "lib/net/net.h"));
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "lib/shape/shape.h"));
}

static void check_script(ctest_t *test, uint32_t step, uint32_t want_len, const char *want_hex) {
    char hex[65];
    CHECK(test, rulesteps_spell(&g_steps, step, &g_work, &g_words));
    CHECK_EQ_U64(test, g_words.arguments[2].len, want_len);
    rulesteps_kit_sha256(g_words.arguments[2], hex);
    CHECK_EQ_STR(test, hex, want_hex);
}

static void t_the_scripts(ctest_t *test) {
    build_base(test, BUILDGRAPH_RELEASE);
    check_script(test, 4u, 180u, "791097f7f07943b2b57a166e6552061513353c14fdb6c6d4283acedf8e256123");
    check_script(test, 11u, 883u, "fe6a5d07ce85ab9600cfdef3f3bf40ca58d1b1e7d494263d4a7cad6d2aabfa2d");
    build_base(test, BUILDGRAPH_FUZZ);
    check_script(test, 6u, 1471u, "9edc5d86c48ac2d2498464d6fb65e58fc8b07d0cb352e86ac5bd9506aa89febc");
}

static void check_stamp_at(ctest_t *test, uint32_t stamp) {
    g_work.stamp = stamp;
    CHECK(test, rulesteps_spell(&g_steps, 12u, &g_work, &g_words));
    CHECK_EQ_U64(test, g_words.input_count, 4u);
    CHECK(test, rulesteps_kit_has_str(g_words.inputs, g_words.input_count, "out/made/lib/words/words.h"));
    CHECK(test, g_work.stamp != 0u);
}

static void t_stamp_wrap_around(ctest_t *test) {
    static const uint32_t starts[] = {UINT32_MAX - 5u, UINT32_MAX - 4u, UINT32_MAX - 2u, UINT32_MAX - 1u, UINT32_MAX};
    build_base(test, BUILDGRAPH_RELEASE);
    check_stamp_at(test, 0u);
    for (uint32_t index = 0u; index < 5u; index++) {
        check_stamp_at(test, starts[index]);
    }
    g_work.stamp = 0u;
    CHECK(test, rulesteps_spell(&g_steps, 10u, &g_work, &g_words));
    g_work.stamp = UINT32_MAX - 1u;
    CHECK_EQ_U64(test, rulesteps_hidden(&g_steps, 3u, &g_work), 1u);
}

CTEST_SUITE("rulesteps_test",
    {"the_steps_of_a_small_tree", t_the_steps_of_a_small_tree},
    {"the_libraries_stand_in_order", t_the_libraries_stand_in_order},
    {"the_walk_is_that_of_the_build_tool", t_the_walk_is_that_of_the_build_tool},
    {"a_header_that_is_not_declared", t_a_header_that_is_not_declared},
    {"a_made_header_is_a_step_before", t_a_made_header_is_a_step_before},
    {"an_unsafe_text_gets_all_it_sees", t_an_unsafe_text_gets_all_it_sees},
    {"the_scripts", t_the_scripts},
    {"stamp_wrap_around", t_stamp_wrap_around}
)
