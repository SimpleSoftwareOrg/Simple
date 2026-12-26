#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/graphask/tests/graphask_kit.h"

static graphask_state folder_state;
static graphask_kit_sink folder_sink;
static char temp_root[GRAPHASK_KIT_PATH];
static char path_one[GRAPHASK_KIT_PATH];
static char path_two[GRAPHASK_KIT_PATH];
static char small_bytes[260];

static void setup_sample(ctest_t *test) {
    CHECK(test, graphask_kit_make_temp(temp_root, sizeof temp_root));
    CHECK(test, graphask_kit_write_file(temp_root, "lib/a/BUCK",
                                        "load(\"@gate//rules:c.bzl\", \"c_library\", \"c_test\")\n"
                                        "c_library(name = \"a\", srcs = [\"a.c\"])\n"
                                        "c_test(name = \"a_test\", srcs = [\"a_test.c\"], deps = [\":a\"])\n"));
    CHECK(test, graphask_kit_write_file(temp_root, "lib/a/a.c", "int alpha(void) { return 1; }\n"));
    CHECK(test, graphask_kit_write_file(temp_root, "lib/a/a_test.c", "int beta(void) { return 0; }\n"));
}

static void t_missing_and_file_root_fail(ctest_t *test) {
    CHECK(test, graphask_kit_make_temp(temp_root, sizeof temp_root));
    CHECK_EQ_I64(test, snprintf(path_one, sizeof path_one, "%s/does_not_exist", temp_root), (int)(strlen(temp_root) + 15u));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, path_one, NULL), GRAPHASK_EXIT_IO);
    CHECK(test, graphask_kit_write_file(temp_root, "plain.txt", "hello\n"));
    CHECK_EQ_I64(test, snprintf(path_two, sizeof path_two, "%s/plain.txt", temp_root), (int)(strlen(temp_root) + 10u));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, path_two, NULL), GRAPHASK_EXIT_IO);
}

static void t_ignored_root_folders_and_unchanged(ctest_t *test) {
    graphask_writer out;
    struct stat before;
    struct stat after;
    setup_sample(test);
    CHECK(test, graphask_kit_write_file(temp_root, ".git/config", "ignored\n"));
    CHECK(test, graphask_kit_write_file(temp_root, "gate/BUCK", "broken syntax {{{\n"));
    CHECK(test, graphask_kit_write_file(temp_root, "buck-out/BUCK", "broken syntax {{{\n"));
    CHECK(test, graphask_kit_write_file(temp_root, "cache/BUCK", "broken syntax {{{\n"));
    CHECK_EQ_U64(test, (uint64_t)stat(temp_root, &before), 0u);
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, NULL), GRAPHASK_OK);
    graphask_kit_sink_reset(&folder_sink, &out);
    CHECK_EQ_U64(test, (uint64_t)graphask_run_args(&folder_state, 1, (const char *const[]){"targets"}, &out), GRAPHASK_OK);
    CHECK(test, graphask_kit_eq(&folder_sink, "//lib/a:a\tc_library\n//lib/a:a_test\tc_test\n"));
    CHECK_EQ_U64(test, (uint64_t)stat(temp_root, &after), 0u);
    CHECK_EQ_U64(test, (uint64_t)before.st_mtime, (uint64_t)after.st_mtime);
}

static void t_non_regular_entry_refused(ctest_t *test) {
    setup_sample(test);
    CHECK(test, graphask_kit_make_fifo(temp_root, "lib/a/pipe"));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, NULL), GRAPHASK_EXIT_IO);
    CHECK(test, strstr(graphask_error(&folder_state), "non-regular") != NULL);
}

static void t_symlink_entry_refused(ctest_t *test) {
    setup_sample(test);
    CHECK(test, graphask_kit_make_symlink(temp_root, "a.c", "lib/a/link.c"));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, NULL), GRAPHASK_EXIT_IO);
    CHECK(test, strstr(graphask_error(&folder_state), "non-regular") != NULL);
}

static void t_unreadable_file_and_dir_fail(ctest_t *test) {
    if (geteuid() == 0u) return;
    setup_sample(test);
    CHECK(test, graphask_kit_write_file(temp_root, "lib/a/secret.txt", "hidden\n"));
    CHECK_EQ_I64(test, snprintf(path_one, sizeof path_one, "%s/lib/a/secret.txt", temp_root), (int)(strlen(temp_root) + 17u));
    CHECK_EQ_U64(test, (uint64_t)chmod(path_one, 0), 0u);
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, NULL), GRAPHASK_EXIT_IO);
    CHECK_EQ_U64(test, (uint64_t)chmod(path_one, 0600), 0u);
    CHECK(test, graphask_kit_make_dir(temp_root, "lib/locked"));
    CHECK_EQ_I64(test, snprintf(path_two, sizeof path_two, "%s/lib/locked", temp_root), (int)(strlen(temp_root) + 11u));
    CHECK_EQ_U64(test, (uint64_t)chmod(path_two, 0), 0u);
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, NULL), GRAPHASK_EXIT_IO);
    CHECK_EQ_U64(test, (uint64_t)chmod(path_two, 0700), 0u);
}

static void t_file_size_and_count_limits(ctest_t *test) {
    graphask_limits limits = graphask_default_limits();
    memset(small_bytes, 'x', sizeof small_bytes);
    setup_sample(test);
    limits.max_files = 3u;
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_OK);
    CHECK(test, graphask_kit_write_file(temp_root, "extra.txt", "four\n"));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_EXIT_IO);
    limits = graphask_default_limits();
    limits.max_file_bytes = 256u;
    graphask_kit_remove_path(temp_root, "extra.txt");
    CHECK(test, graphask_kit_write_bytes(temp_root, "exact.bin", small_bytes, 256u));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_OK);
    CHECK(test, graphask_kit_write_bytes(temp_root, "exact.bin", small_bytes, 257u));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_EXIT_IO);
}

static void t_dir_depth_and_path_limits(ctest_t *test) {
    graphask_limits limits = graphask_default_limits();
    setup_sample(test);
    limits.max_dirs = 3u;
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_OK);
    CHECK(test, graphask_kit_make_dir(temp_root, "lib/b"));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_EXIT_IO);
    limits = graphask_default_limits();
    limits.max_depth = 2u;
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_OK);
    CHECK(test, graphask_kit_make_dir(temp_root, "lib/a/sub"));
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_EXIT_IO);
    limits = graphask_default_limits();
    limits.max_path_bytes = 14u;
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_OK);
    limits.max_path_bytes = 13u;
    CHECK_EQ_U64(test, (uint64_t)graphask_load_dir(&folder_state, temp_root, &limits), GRAPHASK_EXIT_IO);
}

CTEST_SUITE("graphask_folder",
            {"missing_and_file_root_fail", t_missing_and_file_root_fail},
            {"ignored_root_folders_and_unchanged", t_ignored_root_folders_and_unchanged},
            {"non_regular_entry_refused", t_non_regular_entry_refused},
            {"symlink_entry_refused", t_symlink_entry_refused},
            {"unreadable_file_and_dir_fail", t_unreadable_file_and_dir_fail},
            {"file_size_and_count_limits", t_file_size_and_count_limits},
            {"dir_depth_and_path_limits", t_dir_depth_and_path_limits})
