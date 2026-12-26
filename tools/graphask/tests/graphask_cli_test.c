#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/graphask/tests/graphask_kit.h"

static graphask_state cli_state;
static graphask_kit_sink cli_sink;
static char cli_root[GRAPHASK_KIT_PATH];

static void setup_cli_root(ctest_t *test) {
    CHECK(test, graphask_kit_make_temp(cli_root, sizeof cli_root));
    CHECK(test, graphask_kit_write_file(cli_root, "lib/a/BUCK",
                                        "load(\"@gate//rules:c.bzl\", \"c_library\", \"c_test\")\n"
                                        "c_library(name = \"a\", srcs = [\"a.c\"])\n"
                                        "c_test(name = \"a_test\", srcs = [\"a_test.c\"], deps = [\":a\"])\n"));
    CHECK(test, graphask_kit_write_file(cli_root, "lib/a/a.c", "int one(void) { return 1; }\n"));
    CHECK(test, graphask_kit_write_file(cli_root, "lib/a/a_test.c", "int two(void) { return 0; }\n"));
}

static bool fail_write(void *context, const char *bytes, size_t length) {
    (void)context;
    (void)bytes;
    (void)length;
    return false;
}

static void t_cli_usage_and_bad_mode(ctest_t *test) {
    graphask_writer out;
    setup_cli_root(test);
    graphask_kit_sink_reset(&cli_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 2, (const char *const[]){"graphask", cli_root}, &out),
                 GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 3, (const char *const[]){"graphask", cli_root, "nope"}, &out),
                 GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 5,
                 (const char *const[]){"graphask", cli_root, "required", "--mode", "bogus"}, &out), GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "required", "--mode"}, &out), GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 3,
                 (const char *const[]){"graphask", cli_root, "touched"}, &out), GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "touched", "../bad.c"}, &out), GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "touched", "/abs.c"}, &out), GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "digest", "no_colon"}, &out), GRAPHASK_EXIT_USAGE);
}

static void t_cli_commands_and_write_error(ctest_t *test) {
    graphask_writer out;
    graphask_writer broken = {NULL, fail_write};
    setup_cli_root(test);
    graphask_kit_sink_reset(&cli_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "touched", "./lib/a/a.c"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&cli_sink, "//lib/a:a\n//lib/a:a_test\n"));
    graphask_kit_sink_reset(&cli_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "tests", "lib/a"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&cli_sink, "//lib/a:a_test\n"));
    graphask_kit_sink_reset(&cli_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "digest", "//lib/a:a"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_same_hex64(graphask_kit_output(&cli_sink), false));
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "touched", "lib/a/a.c"}, &broken), GRAPHASK_EXIT_OUTPUT);
}

static void t_cli_backslash_refused(ctest_t *test) {
    graphask_writer out;
    setup_cli_root(test);
    graphask_kit_sink_reset(&cli_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "touched", "lib\\a\\a.c"}, &out), GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "parents", "lib\\a"}, &out), GRAPHASK_EXIT_USAGE);
    CHECK_EQ_U64(test, (uint64_t)graphask_command(&cli_state, 4,
                 (const char *const[]){"graphask", cli_root, "digest", "lib\\a:a"}, &out), GRAPHASK_EXIT_USAGE);
}

CTEST_SUITE("graphask_cli",
            {"cli_usage_and_bad_mode", t_cli_usage_and_bad_mode},
            {"cli_commands_and_write_error", t_cli_commands_and_write_error},
            {"cli_backslash_refused", t_cli_backslash_refused})
