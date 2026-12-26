#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/graphask/tests/graphask_kit.h"

static graphask_state test_state;
static graphask_kit_tree test_tree;
static graphask_kit_sink test_sink;

static int ask_base(const char *const *words, int count) {
    graphask_writer out;
    graphask_kit_base(&test_tree);
    if (graphask_kit_build(&test_state, &test_tree) != GRAPHASK_OK) return -1;
    graphask_kit_sink_reset(&test_sink, &out);
    return graphask_run_args(&test_state, count, words, &out);
}

static const char users_of_b[] =
    "//lib/a-b:b\n//lib/a-b:b_fuzz\n//lib/a-b:b_test\n//lib/a/deep:deep\n//lib/a1:a1\n";

static void t_touched_files_and_includers(ctest_t *test) {
    static const char *const header[] = {"touched", "lib/a/a.h"};
    static const char *const source[] = {"touched", "lib/a-b/src/more.c"};
    static const char *const embed[] = {"touched", "lib/a/deep/words.txt"};
    static const char *const pair[] = {"touched", "lib/a-b/src/more.c", "lib/a/deep/words.txt"};
    CHECK_EQ_U64(test, (uint64_t)ask_base(header, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink,
                                "//lib/a-b:b\n//lib/a-b:b_fuzz\n//lib/a-b:b_test\n"
                                "//lib/a/deep:deep\n//lib/a1:a1\n//lib/a:a\n//lib/a:a_test\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(source, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, users_of_b));
    CHECK_EQ_U64(test, (uint64_t)ask_base(embed, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a/deep:words\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(pair, 3), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink,
                                "//lib/a-b:b\n//lib/a-b:b_fuzz\n//lib/a-b:b_test\n"
                                "//lib/a/deep:deep\n//lib/a/deep:words\n//lib/a1:a1\n"));
}

static void t_touched_missing_and_buck(ctest_t *test) {
    static const char *const readme[] = {"touched", "lib/a/README.md"};
    static const char *const buck[] = {"touched", "lib/a1/BUCK"};
    static const char *const gone[] = {"touched", "lib/a-b/gone.c"};
    static const char *const outside[] = {"touched", "missing.c"};
    CHECK_EQ_U64(test, (uint64_t)ask_base(readme, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, ""));
    CHECK_EQ_U64(test, (uint64_t)ask_base(buck, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a1:a1\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(gone, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, users_of_b));
    CHECK_EQ_U64(test, (uint64_t)ask_base(outside, 2), GRAPHASK_EXIT_MISSING);
}

static void t_touched_reaches_users_that_do_not_include(ctest_t *test) {
    static const char *const source[] = {"touched", "lib/a/deep/deep.c"};
    CHECK_EQ_U64(test, (uint64_t)ask_base(source, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a/deep:deep\n//lib/a1:a1\n"));
}

static void t_parents_of_package(ctest_t *test) {
    static const char *const pkg_a[] = {"parents", "lib/a"};
    static const char *const pkg_b[] = {"parents", "//lib/a-b"};
    static const char *const pkg_deep[] = {"parents", "simple//lib/a/deep"};
    static const char *const missing[] = {"parents", "lib/nope"};
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_a, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink,
                                "//lib/a-b:b\n//lib/a-b:b_fuzz\n//lib/a-b:b_test\n//lib/a:a\n//lib/a:a_test\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_b, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink,
                                "//lib/a-b:b\n//lib/a-b:b_fuzz\n//lib/a-b:b_test\n//lib/a/deep:deep\n//lib/a/deep:words\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_deep, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a/deep:deep\n//lib/a/deep:words\n//lib/a1:a1\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(missing, 2), GRAPHASK_EXIT_MISSING);
}

static void t_users_of_package(ctest_t *test) {
    static const char *const pkg_a[] = {"users", "lib/a"};
    static const char *const pkg_a1[] = {"users", "lib/a1"};
    static const char *const missing[] = {"users", "lib/nope"};
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_a, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink,
                                "//lib/a-b:b\n//lib/a-b:b_fuzz\n//lib/a-b:b_test\n"
                                "//lib/a/deep:deep\n//lib/a1:a1\n//lib/a:a\n//lib/a:a_test\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_a1, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a1:a1\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(missing, 2), GRAPHASK_EXIT_MISSING);
}

static void t_tests_of_packages(ctest_t *test) {
    static const char *const pkg_a[] = {"tests", "lib/a"};
    static const char *const pkg_b[] = {"tests", "lib/a-b"};
    static const char *const pkg_a1[] = {"tests", "lib/a1"};
    static const char *const both[] = {"tests", "lib/a", "lib/a-b"};
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_a, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a-b:b_test\n//lib/a:a_test\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_b, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a-b:b_test\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(pkg_a1, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, ""));
    CHECK_EQ_U64(test, (uint64_t)ask_base(both, 3), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a-b:b_test\n//lib/a:a_test\n"));
}

static void t_required_by_mode(ctest_t *test) {
    static const char *const all_mode[] = {"required"};
    static const char *const rel_mode[] = {"required", "--mode", "release"};
    static const char *const san_mode[] = {"required", "--mode", "sanitizer"};
    static const char *const short_san[] = {"required", "--mode", "san"};
    static const char *const fuzz_mode[] = {"required", "--mode", "fuzz"};
    static const char *const all_expected =
        "//lib/a-b:b\n//lib/a-b:b_fuzz\n//lib/a-b:b_test\n//lib/a/deep:deep\n"
        "//lib/a/deep:words\n//lib/a1:a1\n//lib/a:a\n//lib/a:a_test\n";
    static const char *const non_fuzz =
        "//lib/a-b:b\n//lib/a-b:b_test\n//lib/a/deep:deep\n"
        "//lib/a/deep:words\n//lib/a1:a1\n//lib/a:a\n//lib/a:a_test\n";
    CHECK_EQ_U64(test, (uint64_t)ask_base(all_mode, 1), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, all_expected));
    CHECK_EQ_U64(test, (uint64_t)ask_base(rel_mode, 3), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, non_fuzz));
    CHECK_EQ_U64(test, (uint64_t)ask_base(san_mode, 3), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, non_fuzz));
    CHECK_EQ_U64(test, (uint64_t)ask_base(short_san, 3), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, non_fuzz));
    CHECK_EQ_U64(test, (uint64_t)ask_base(fuzz_mode, 3), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a-b:b_fuzz\n"));
}

static void t_digest_known_and_unsure(ctest_t *test) {
    static const char *const known[] = {"digest", "//lib/a:a"};
    static const char *const missing[] = {"digest", "//lib/a:nope"};
    graphask_writer out;
    core_str_t first;
    CHECK_EQ_U64(test, (uint64_t)ask_base(known, 2), GRAPHASK_OK);
    first = graphask_kit_output(&test_sink);
    CHECK(test, graphask_kit_same_hex64(first, false));
    CHECK_EQ_U64(test, (uint64_t)ask_base(missing, 2), GRAPHASK_EXIT_MISSING);
    graphask_kit_put(&test_tree, "lib/a/BUCK",
                     "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                     "c_library(name = \"a\", srcs = [\"src/a.c\"], deps = [\":gone\"])\n");
    CHECK_EQ_U64(test, (uint64_t)graphask_kit_build(&test_state, &test_tree), GRAPHASK_OK);
    graphask_kit_sink_reset(&test_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_run_args(&test_state, 2, known, &out), GRAPHASK_EXIT_GRAPH);
    CHECK(test, graphask_kit_same_hex64(graphask_kit_output(&test_sink), true));
}

static void t_targets_and_deps(ctest_t *test) {
    static const char *const targets_cmd[] = {"targets"};
    static const char *const deps_one[] = {"deps", "//lib/a-b:b"};
    static const char *const deps_all[] = {"deps"};
    static const char *const expected_targets =
        "//lib/a-b:b\tc_library\n//lib/a-b:b_fuzz\tc_fuzz\n//lib/a-b:b_test\tc_test\n"
        "//lib/a/deep:deep\tc_library\n//lib/a/deep:words\tc_embed\n//lib/a1:a1\tc_binary\n"
        "//lib/a:a\tc_library\n//lib/a:a_test\tc_test\n";
    static const char *const expected_deps =
        "//lib/a-b:b\t//lib/a:a\n//lib/a-b:b_fuzz\t//lib/a-b:b\n//lib/a-b:b_test\t//lib/a-b:b\n"
        "//lib/a/deep:deep\t//lib/a-b:b\n//lib/a1:a1\t//lib/a/deep:deep\n//lib/a:a_test\t//lib/a:a\n";
    CHECK_EQ_U64(test, (uint64_t)ask_base(targets_cmd, 1), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, expected_targets));
    CHECK_EQ_U64(test, (uint64_t)ask_base(deps_one, 2), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a:a\n"));
    CHECK_EQ_U64(test, (uint64_t)ask_base(deps_all, 1), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, expected_deps));
}

static void t_sorted_by_bytes(ctest_t *test) {
    static const char *const targets_cmd[] = {"targets"};
    graphask_writer out;
    const char *text;
    const char *deep_pos;
    const char *a_pos;
    CHECK_EQ_U64(test, (uint64_t)ask_base(targets_cmd, 1), GRAPHASK_OK);
    text = test_sink.bytes;
    deep_pos = strstr(text, "//lib/a/deep:deep");
    a_pos = strstr(text, "//lib/a:a");
    CHECK(test, deep_pos != NULL && a_pos != NULL && deep_pos < a_pos);
    graphask_kit_put(&test_tree, "lib/a-b/BUCK",
                     "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                     "c_library(name = \"b\", srcs = [\"src/b.c\"], deps = [\"//lib/a:a\"], exported_deps = [\"//lib/a:a\"])\n");
    CHECK_EQ_U64(test, (uint64_t)graphask_kit_build(&test_state, &test_tree), GRAPHASK_OK);
    graphask_kit_sink_reset(&test_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_run_args(&test_state, 2, (const char *const[]){"deps", "//lib/a-b:b"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//lib/a:a\n"));
}

static void t_root_package_accepted(ctest_t *test) {
    graphask_writer out;
    graphask_kit_clear(&test_tree);
    graphask_kit_put(&test_tree, "BUCK",
                     "load(\"@gate//rules:c.bzl\", \"c_library\")\n"
                     "c_library(name = \"root\", srcs = [\"root.c\"])\n");
    graphask_kit_put(&test_tree, "root.c", "int root_value(void) { return 0; }\n");
    CHECK_EQ_U64(test, (uint64_t)graphask_kit_build(&test_state, &test_tree), GRAPHASK_OK);
    graphask_kit_sink_reset(&test_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_run_args(&test_state, 2, (const char *const[]){"parents", ""}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//:root\n"));
    graphask_kit_sink_reset(&test_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_run_args(&test_state, 2, (const char *const[]){"parents", "//"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//:root\n"));
    graphask_kit_sink_reset(&test_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_run_args(&test_state, 2, (const char *const[]){"users", "//"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&test_sink, "//:root\n"));
    graphask_kit_sink_reset(&test_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_run_args(&test_state, 2, (const char *const[]){"digest", "//:root"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_same_hex64(graphask_kit_output(&test_sink), false));
}

CTEST_SUITE("graphask_ask",
            {"touched_files_and_includers", t_touched_files_and_includers},
            {"touched_missing_and_buck", t_touched_missing_and_buck},
            {"touched_reaches_users_that_do_not_include", t_touched_reaches_users_that_do_not_include},
            {"parents_of_package", t_parents_of_package},
            {"users_of_package", t_users_of_package},
            {"tests_of_packages", t_tests_of_packages},
            {"required_by_mode", t_required_by_mode},
            {"digest_known_and_unsure", t_digest_known_and_unsure},
            {"targets_and_deps", t_targets_and_deps},
            {"sorted_by_bytes", t_sorted_by_bytes},
            {"root_package_accepted", t_root_package_accepted})
