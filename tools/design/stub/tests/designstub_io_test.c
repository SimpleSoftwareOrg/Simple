#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/design/stub/tests/designstub_kit.h"

extern int symlink(const char *target, const char *linkpath);

static char dir_one[256];
static char dir_two[256];
static char path_buf[512];
static char target_file[512];
static char cli_out[DESIGNSTUB_OUT_BYTES];
static designstub_error test_error;

static void write_marker(const char *path, const char *text) {
    FILE *handle = fopen(path, "wb");
    if (handle == NULL) return;
    (void)fwrite(text, 1u, strlen(text), handle);
    (void)fclose(handle);
}

static void write_design_file(const char *dir, const char *name, core_str_t text) {
    (void)snprintf(path_buf, sizeof path_buf, "%s/%s", dir, name);
    FILE *handle = fopen(path_buf, "wb");
    if (handle == NULL) return;
    (void)fwrite(text.ptr, 1u, text.len, handle);
    (void)fclose(handle);
}

static void remove_design_inputs(const char *dir) {
    static const char *const names[] = {"analysis.design", "door.design", "entry.design", "book.design"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        (void)snprintf(path_buf, sizeof path_buf, "%s/%s", dir, names[index]);
        (void)unlink(path_buf);
    }
    (void)rmdir(dir);
}

static void t_command_figures_flag_is_preserved(ctest_t *test) {
    CHECK(test, designstub_kit_make_temp(dir_one, sizeof dir_one, "cli_in"));
    CHECK(test, designstub_kit_make_temp(dir_two, sizeof dir_two, "cli_out"));
    write_design_file(dir_one, "analysis.design", designstub_kit_analysis());
    write_design_file(dir_one, "door.design", designstub_kit_root_design());
    write_design_file(dir_one, "entry.design", designstub_kit_mid_design());
    write_design_file(dir_one, "book.design", designstub_kit_leaf_design());
    char *bad_words[] = {"designstub", "--figures", "door.other", dir_one, dir_two};
    designstub_call bad_call = {.words = bad_words, .count = 5, .out = cli_out, .out_bytes = sizeof cli_out};
    CHECK_EQ_U64(test, (uint64_t)designstub_command(&bad_call, &designstub_kit_state), 1u);
    CHECK(test, core_str_find(bad_call.text, core_str_from_cstr("plan_unknown_figure")) != CORE_NPOS);
    char *good_words[] = {"designstub", "--figures", "door.refused", dir_one, dir_two};
    designstub_call good_call = {.words = good_words, .count = 5, .out = cli_out, .out_bytes = sizeof cli_out};
    CHECK_EQ_U64(test, (uint64_t)designstub_command(&good_call, &designstub_kit_state), 0u);
    (void)snprintf(path_buf, sizeof path_buf, "%s/README.md", dir_two);
    CHECK(test, access(path_buf, R_OK) == 0);
    designstub_kit_clean(dir_two);
    remove_design_inputs(dir_one);
}

static void t_it_never_writes_into_a_folder_that_is_not_empty(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)designstub_kit_run_example(), 0u);
    CHECK(test, designstub_kit_make_temp(dir_one, sizeof dir_one, "nonempty"));
    (void)snprintf(path_buf, sizeof path_buf, "%s/.hidden", dir_one);
    write_marker(path_buf, "keep");
    CHECK_EQ_U64(test, (uint64_t)designstub_write_dir(dir_one, &designstub_kit_state, &test_error), 2u);
    CHECK_EQ_STR(test, test_error.rule, "out_not_empty");
    (void)snprintf(path_buf, sizeof path_buf, "%s/README.md", dir_one);
    CHECK(test, access(path_buf, F_OK) != 0);
    (void)snprintf(path_buf, sizeof path_buf, "%s/.hidden", dir_one);
    (void)unlink(path_buf);
    (void)rmdir(dir_one);
}

static void t_never_writes_through_symlink_out(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)designstub_kit_run_example(), 0u);
    CHECK(test, designstub_kit_make_temp(dir_one, sizeof dir_one, "target"));
    CHECK(test, designstub_kit_make_temp(dir_two, sizeof dir_two, "holder"));
    (void)snprintf(path_buf, sizeof path_buf, "%s/link_out", dir_two);
    CHECK_EQ_I64(test, symlink(dir_one, path_buf), 0);
    CHECK_EQ_U64(test, (uint64_t)designstub_write_dir(path_buf, &designstub_kit_state, &test_error), 2u);
    (void)unlink(path_buf);
    (void)snprintf(path_buf, sizeof path_buf, "%s/README.md", dir_one);
    CHECK(test, access(path_buf, F_OK) != 0);
    (void)rmdir(dir_two);
    (void)rmdir(dir_one);
}

static void t_a_slash_or_dot_after_a_link_is_refused(ctest_t *test) {
    static const char *const ends[] = {"/", "//", "/.", "/./", "/./."};
    CHECK_EQ_I64(test, designstub_kit_run_example(), 0);
    CHECK(test, designstub_kit_make_temp(dir_one, sizeof dir_one, "behind"));
    CHECK(test, designstub_kit_make_temp(dir_two, sizeof dir_two, "link"));
    (void)snprintf(target_file, sizeof target_file, "%s/link_out", dir_two);
    CHECK_EQ_I64(test, symlink(dir_one, target_file), 0);
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        (void)snprintf(path_buf, sizeof path_buf, "%s%s", target_file, ends[index]);
        CHECK_EQ_I64(test, designstub_write_dir(path_buf, &designstub_kit_state, &test_error), 2);
        CHECK_EQ_STR(test, test_error.rule, "bad_out");
    }
    CHECK_EQ_I64(test, unlink(target_file), 0);
    CHECK_EQ_I64(test, rmdir(dir_two), 0);
    CHECK_EQ_I64(test, rmdir(dir_one), 0);
}

static void t_never_writes_through_symlink_child_or_leaf(ctest_t *test) {
    CHECK(test, designstub_kit_make_temp(dir_one, sizeof dir_one, "outside"));
    CHECK(test, designstub_kit_make_temp(dir_two, sizeof dir_two, "root"));
    int64_t root_fd = posix_fs_sys_libc.open_dir(NULL, dir_two);
    CHECK(test, root_fd >= 0);
    (void)snprintf(path_buf, sizeof path_buf, "%s/escape_dir", dir_two);
    CHECK_EQ_I64(test, symlink(dir_one, path_buf), 0);
    CHECK_EQ_U64(test, (uint64_t)designstub_write_path((int)root_fd, "escape_dir/bad.c", core_str_from_cstr("x"), &test_error), 2u);
    (void)unlink(path_buf);
    (void)snprintf(path_buf, sizeof path_buf, "%s/bad.c", dir_one);
    CHECK(test, access(path_buf, F_OK) != 0);
    (void)snprintf(target_file, sizeof target_file, "%s/outside.c", dir_one);
    write_marker(target_file, "safe");
    (void)snprintf(path_buf, sizeof path_buf, "%s/escape_file.c", dir_two);
    CHECK_EQ_I64(test, symlink(target_file, path_buf), 0);
    CHECK_EQ_U64(test, (uint64_t)designstub_write_path((int)root_fd, "escape_file.c", core_str_from_cstr("x"), &test_error), 2u);
    (void)unlink(path_buf);
    (void)posix_fs_sys_libc.close(NULL, (int)root_fd);
    (void)unlink(target_file);
    (void)rmdir(dir_two);
    (void)rmdir(dir_one);
}

static void t_refuses_traversal_path(ctest_t *test) {
    CHECK(test, !designstub_rel_path_valid(core_str_from_cstr("")));
    CHECK(test, !designstub_rel_path_valid(core_str_from_cstr("/abs/file.c")));
    CHECK(test, !designstub_rel_path_valid(core_str_from_cstr("../escape.c")));
    CHECK(test, !designstub_rel_path_valid(core_str_from_cstr("a/../escape.c")));
    CHECK(test, !designstub_rel_path_valid(core_str_from_cstr("a//b.c")));
    CHECK(test, !designstub_rel_path_valid(core_str_from_cstr("a/./b.c")));
    CHECK(test, !designstub_rel_path_valid(core_str_from_cstr("a/b/")));
    CHECK(test, designstub_rel_path_valid(core_str_from_cstr("systems/door/entry/book/src/book_on.c")));
}

static void t_writes_clean_empty_folder(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)designstub_kit_run_example(), 0u);
    CHECK(test, designstub_kit_make_temp(dir_one, sizeof dir_one, "clean"));
    CHECK_EQ_U64(test, (uint64_t)designstub_write_dir(dir_one, &designstub_kit_state, &test_error), 0u);
    (void)snprintf(path_buf, sizeof path_buf, "%s/lib/mod/door/catalog/door_catalog.h", dir_one);
    CHECK(test, access(path_buf, R_OK) == 0);
    (void)snprintf(path_buf, sizeof path_buf, "%s/systems/door/entry/book/src/book_on.c", dir_one);
    CHECK(test, access(path_buf, R_OK) == 0);
    designstub_kit_clean(dir_one);
}

CTEST_SUITE("designstub_io",
            {"it_never_writes_into_a_folder_that_is_not_empty", t_it_never_writes_into_a_folder_that_is_not_empty},
            {"never_writes_through_symlink_out", t_never_writes_through_symlink_out},
            {"a_slash_or_dot_after_a_link_is_refused", t_a_slash_or_dot_after_a_link_is_refused},
            {"never_writes_through_symlink_child_or_leaf", t_never_writes_through_symlink_child_or_leaf},
            {"refuses_traversal_path", t_refuses_traversal_path},
            {"writes_clean_empty_folder", t_writes_clean_empty_folder},
            {"command_figures_flag_is_preserved", t_command_figures_flag_is_preserved})
