#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/own_file.h"
#include "tools/design/step/tests/designstep_kit.h"

extern int symlink(const char *target, const char *linkpath);
extern int32_t mkfifo(const char *pathname, uint32_t mode);

static char in_dir[256];
static char out_dir[256];
static char out_file[384];
static char link_path[384];
static char target_path[384];
static char trailing[390];
static char long_leaf_name[DESIGNSTEP_NAME_BYTES + 2u];
static char long_leaf_path[DESIGNSTEP_PATH_BYTES];
static char file_buf[DESIGNSTEP_REPORT_BYTES];
static int fail_step;
static int seen_fsync;
static posix_fs_sys_t real_sys;

static int64_t fail_write_fn(void *ctx, int file_fd, const void *buf, size_t len) {
    if (fail_step == 1) return -EIO;
    return real_sys.write(ctx, file_fd, buf, len);
}

static int64_t fail_fsync_fn(void *ctx, int target_fd) {
    seen_fsync++;
    if (fail_step == 2 && seen_fsync == 1) return -EIO;
    if (fail_step == 4 && seen_fsync == 2) return -EIO;
    return real_sys.fsync(ctx, target_fd);
}

static int64_t fail_rename_fn(void *ctx, int dir_fd, const char *from, const char *target) {
    if (fail_step == 3) return -EIO;
    return real_sys.renameat(ctx, dir_fd, from, target);
}

static void write_valid_inputs(void) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    designstep_kit_write_file(in_dir, "agreed.design", agreed);
    designstep_kit_write_file(in_dir, "result.design", result);
    designstep_kit_write_file(in_dir, "examples.txt", core_str_from_cstr("X1 passed\nX2 passed\n"));
}

static void clean_all(void) {
    designstep_kit_drop_file(in_dir, "agreed.design");
    designstep_kit_drop_file(in_dir, "result.design");
    designstep_kit_drop_file(in_dir, "examples.txt");
    designstep_kit_drop_file(in_dir, "real.design");
    (void)unlink(out_file);
    (void)unlink(link_path);
    (void)unlink(target_path);
    designstep_kit_drop_dirs(in_dir, out_dir);
}

static void t_empty_or_missing_inputs_exit_2(ctest_t *test) {
    CHECK(test, designstep_kit_make_dirs(in_dir, sizeof in_dir, out_dir, sizeof out_dir));
    (void)snprintf(out_file, sizeof out_file, "%s/report.txt", out_dir);
    designstep_kit_write_file(out_dir, "report.txt", core_str_from_cstr("old"));
    char *words[] = {"designstep", "rules", in_dir, out_file};
    designstep_call call = {.words = words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&call, &designstep_kit_state), 2);
    CHECK(test, access(out_file, F_OK) != 0);
    write_valid_inputs();
    designstep_kit_drop_file(in_dir, "examples.txt");
    designstep_kit_write_file(out_dir, "report.txt", core_str_from_cstr("old"));
    char *ex_words[] = {"designstep", "examples", in_dir, out_file};
    designstep_call ex_call = {.words = ex_words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&ex_call, &designstep_kit_state), 2);
    CHECK(test, access(out_file, F_OK) != 0);
    core_str_t card = core_str_from_cstr(
        "form 1\nkind card\nname door.note\ngoal A note.\nrule R1 One rule.\nexample X1 for R1\n"
        "when door.scan ticket=1\nthen door.refused ticket=1\nwhere systems/door\ndone make\nnot none\nneeds none\n");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, card, designstep_kit_make_result(card, ""), (core_str_t){"", 0u}), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_kind");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, designstep_kit_agreed_no_rules(), designstep_kit_agreed_no_rules(), (core_str_t){"", 0u}), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_kind");
    clean_all();
}

static void t_atomic_write_and_stale_out_removed_on_error(ctest_t *test) {
    CHECK(test, designstep_kit_make_dirs(in_dir, sizeof in_dir, out_dir, sizeof out_dir));
    (void)snprintf(out_file, sizeof out_file, "%s/report.txt", out_dir);
    write_valid_inputs();
    real_sys = posix_fs_own_sys();
    posix_fs_sys_t fake = real_sys;
    fake.write = fail_write_fn;
    fake.fsync = fail_fsync_fn;
    fake.renameat = fail_rename_fn;
    for (int step = 1; step <= 4; step++) {
        fail_step = step;
        seen_fsync = 0;
        designstep_kit_write_file(out_dir, "report.txt", core_str_from_cstr("stale"));
        char *words[] = {"designstep", "rules", in_dir, out_file};
        designstep_call call = {
            .words = words, .count = 4, .sys = &fake, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
        CHECK_EQ_I64(test, designstep_command(&call, &designstep_kit_state), 2);
        CHECK(test, access(out_file, F_OK) != 0);
    }
    char *ok_words[] = {"designstep", "rules", in_dir, out_file};
    designstep_call ok_call = {.words = ok_words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&ok_call, &designstep_kit_state), 0);
    size_t got_len = 0u;
    CHECK(test, designstep_kit_read_file(out_file, file_buf, sizeof file_buf, &got_len));
    checkreport_refusal refusal;
    CHECK(test, checkreport_read((core_str_t){file_buf, got_len}, &designstep_kit_report, &refusal));
    clean_all();
}

static void check_trailing_out(ctest_t *test) {
    static const char *const suffixes[3] = {"/", "/.", "/.."};
    static const char *const bare[2] = {".", ".."};
    for (size_t index = 0u; index < 3u; index++) {
        (void)snprintf(trailing, sizeof trailing, "%s%s", out_dir, suffixes[index]);
        designstep_reset(&designstep_kit_state);
        CHECK_EQ_I64(test, designstep_write_out_with(trailing, core_str_from_cstr("x"), &posix_fs_sys_libc, &designstep_kit_state), 2);
        CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_out");
    }
    for (size_t index = 0u; index < 2u; index++) {
        designstep_reset(&designstep_kit_state);
        CHECK_EQ_I64(test, designstep_write_out_with(bare[index], core_str_from_cstr("x"), &posix_fs_sys_libc, &designstep_kit_state), 2);
        CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_out");
    }
}

static void check_non_regular_inputs(ctest_t *test) {
    (void)snprintf(link_path, sizeof link_path, "%s/examples.txt", in_dir);
    designstep_kit_drop_file(in_dir, "examples.txt");
    CHECK_EQ_I64(test, mkfifo(link_path, 0600u), 0);
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_EXAMPLES, in_dir, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "unreadable_file");
    CHECK_EQ_I64(test, unlink(link_path), 0);
    CHECK_EQ_I64(test, mkdir(link_path, 0700u), 0);
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_EXAMPLES, in_dir, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "unreadable_file");
    CHECK_EQ_I64(test, rmdir(link_path), 0);
    designstep_kit_write_file(in_dir, "examples.txt", core_str_from_cstr("X1 passed\nX2 passed\n"));
}

static void check_out_kept_when_invalid(ctest_t *test) {
    memset(long_leaf_name, 'a', DESIGNSTEP_NAME_BYTES + 1u);
    long_leaf_name[DESIGNSTEP_NAME_BYTES + 1u] = '\0';
    designstep_kit_write_file(out_dir, long_leaf_name, core_str_from_cstr("keep"));
    (void)snprintf(long_leaf_path, sizeof long_leaf_path, "%s/%s", out_dir, long_leaf_name);
    CHECK_EQ_I64(test, access(long_leaf_path, F_OK), 0);
    char *words[] = {"designstep", "other", in_dir, long_leaf_path};
    designstep_call call = {.words = words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&call, &designstep_kit_state), 2);
    CHECK_EQ_I64(test, access(long_leaf_path, F_OK), 0);
    (void)unlink(long_leaf_path);
    (void)snprintf(trailing, sizeof trailing, "%s/no_such_dir/report.txt", out_dir);
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_write_out_with(trailing, core_str_from_cstr("x"), &posix_fs_sys_libc, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_out");
}

static void check_input_kept(ctest_t *test, const char *check, const char *name) {
    size_t before = 0u;
    size_t after = 0u;
    static char kept[DESIGNSTEP_FILE_BYTES];
    (void)snprintf(out_file, sizeof out_file, "%s/%s", in_dir, name);
    CHECK(test, designstep_kit_read_file(out_file, kept, sizeof kept, &before));
    char check_word[16];
    (void)snprintf(check_word, sizeof check_word, "%s", check);
    char *words[] = {"designstep", check_word, in_dir, out_file};
    designstep_call call = {.words = words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&call, &designstep_kit_state), 2);
    CHECK(test, designstep_kit_read_file(out_file, file_buf, sizeof file_buf, &after));
    CHECK(test, core_str_eq((core_str_t){file_buf, after}, (core_str_t){kept, before}));
}

static void t_an_input_named_as_out_stays_as_it_is(ctest_t *test) {
    static const char *const names[3] = {"agreed.design", "result.design", "examples.txt"};
    static const char *const checks[3] = {"rules", "examples", "other"};
    CHECK(test, designstep_kit_make_dirs(in_dir, sizeof in_dir, out_dir, sizeof out_dir));
    write_valid_inputs();
    designstep_kit_write_file(in_dir, "examples.txt", core_str_from_cstr("X1 passed\nX2 passed\n"));
    for (size_t index = 0u; index < 9u; index++) check_input_kept(test, checks[index / 3u], names[index % 3u]);
    designstep_kit_write_file(in_dir, "result.design", core_str_from_cstr("no form\n"));
    check_input_kept(test, "rules", "agreed.design");
    clean_all();
}

static void t_symlinks_and_bad_out_paths_refused(ctest_t *test) {
    CHECK(test, designstep_kit_make_dirs(in_dir, sizeof in_dir, out_dir, sizeof out_dir));
    write_valid_inputs();
    (void)snprintf(target_path, sizeof target_path, "%s/real.design", in_dir);
    (void)snprintf(link_path, sizeof link_path, "%s/agreed.design", in_dir);
    designstep_kit_write_file(in_dir, "real.design", designstep_kit_agreed_design());
    designstep_kit_drop_file(in_dir, "agreed.design");
    CHECK_EQ_I64(test, symlink(target_path, link_path), 0);
    (void)snprintf(out_file, sizeof out_file, "%s/report.txt", out_dir);
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_RULES, in_dir, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "unreadable_file");
    (void)unlink(link_path);
    designstep_kit_write_file(in_dir, "agreed.design", designstep_kit_agreed_design());
    check_non_regular_inputs(test);
    (void)snprintf(target_path, sizeof target_path, "%s/keep.txt", out_dir);
    designstep_kit_write_file(out_dir, "keep.txt", core_str_from_cstr("keep"));
    CHECK_EQ_I64(test, symlink(target_path, out_file), 0);
    char *words[] = {"designstep", "rules", in_dir, out_file};
    designstep_call call = {.words = words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&call, &designstep_kit_state), 0);
    size_t got_len = 0u;
    CHECK(test, designstep_kit_read_file(target_path, file_buf, sizeof file_buf, &got_len));
    CHECK(test, core_str_eq((core_str_t){file_buf, got_len}, core_str_from_cstr("keep")));
    check_trailing_out(test);
    check_out_kept_when_invalid(test);
    clean_all();
}

CTEST_SUITE("designstep_io",
            {"empty_or_missing_inputs_exit_2", t_empty_or_missing_inputs_exit_2},
            {"atomic_write_and_stale_out_removed_on_error", t_atomic_write_and_stale_out_removed_on_error},
            {"an_input_named_as_out_stays_as_it_is", t_an_input_named_as_out_stays_as_it_is},
            {"symlinks_and_bad_out_paths_refused", t_symlinks_and_bad_out_paths_refused})
