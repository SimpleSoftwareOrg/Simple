#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/app/factory_places.h"
#include "apps/factory/check/hands/tests/hands_kit.h"
#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { WORDS_GROUP_CAP = HANDS_KIT_GROUP_BYTES + RAWFILE_COMMIT_BYTES };

static hands_work work;
static hands_kit_log words_log;
static posix_fs_t words_fs;
static _Alignas(16) unsigned char words_group[WORDS_GROUP_CAP];
static _Alignas(8) unsigned char words_payload[1024];
static char temp_dir[HANDS_KIT_DIR_BUF];
static char old_file[HANDS_KIT_DIR_BUF + 32];
static char new_file[HANDS_KIT_DIR_BUF + 32];
static char missing_dir[HANDS_KIT_DIR_BUF + 32];
static char events_file[HANDS_KIT_DIR_BUF + 32];
static char err_file[HANDS_KIT_DIR_BUF + 32];

static void setup_files(ctest_t *test, const char *old_text, const char *new_text) {
    CHECK(test, hands_kit_make_temp_dir(temp_dir, sizeof temp_dir));
    (void)snprintf(old_file, sizeof old_file, "%s/old.txt", temp_dir);
    (void)snprintf(new_file, sizeof new_file, "%s/new.txt", temp_dir);
    (void)snprintf(missing_dir, sizeof missing_dir, "%s/missing", temp_dir);
    (void)snprintf(events_file, sizeof events_file, "%s/events.raw", temp_dir);
    (void)snprintf(err_file, sizeof err_file, "%s/err.txt", temp_dir);
    CHECK(test, hands_kit_write_file(old_file, old_text, strlen(old_text)));
    CHECK(test, hands_kit_write_file(new_file, new_text, strlen(new_text)));
}

static void drop_files(void) {
    (void)unlink(old_file);
    (void)unlink(new_file);
    (void)unlink(events_file);
    (void)unlink(err_file);
    (void)rmdir(missing_dir);
    (void)rmdir(temp_dir);
}

static bool write_one_event(void) {
    const hands_kit_start_spec spec = {1u, "docker", "work", NULL, NULL};
    uint32_t len = hands_kit_pack_start(words_payload, sizeof words_payload, &spec);
    const hands_kit_event item = {(uint16_t)(FACTORY_TASK + 1u), RUN_PROC_START_WANTED, 1u, words_payload, len};
    if (posix_fs_open(&words_fs, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){temp_dir, 0700}) != PORTS_KFS_OK) return false;
    bool good = len > 0u && hands_kit_log_begin(&words_log, posix_fs_port(&words_fs), words_group, sizeof words_group);
    good = good && hands_kit_log_event(&words_log, &item);
    good = hands_kit_log_finish(&words_log) && good;
    posix_fs_close(&words_fs);
    return good;
}

static void t_usage_and_bad_words_give_exit_3(ctest_t *test) {
    char prog[] = "factory-hands";
    char list_cmd[] = "list";
    char cmp_cmd[] = "compare";
    char other[] = "other";
    char path[] = "/no/such/path";
    char *too_few[] = {prog};
    char *bad_cmd[] = {prog, other, path};
    char *list_short[] = {prog, list_cmd};
    char *list_long[] = {prog, list_cmd, path, path};
    char *cmp_short[] = {prog, cmp_cmd, path};
    char *cmp_long[] = {prog, cmp_cmd, path, path, path};
    CHECK_EQ_I64(test, hands_main(&work, 1, too_few), HANDS_EXIT_USAGE);
    CHECK_EQ_I64(test, hands_main(&work, 3, bad_cmd), HANDS_EXIT_USAGE);
    CHECK_EQ_I64(test, hands_main(&work, 2, list_short), HANDS_EXIT_USAGE);
    CHECK_EQ_I64(test, hands_main(&work, 4, list_long), HANDS_EXIT_USAGE);
    CHECK_EQ_I64(test, hands_main(&work, 3, cmp_short), HANDS_EXIT_USAGE);
    CHECK_EQ_I64(test, hands_main(&work, 5, cmp_long), HANDS_EXIT_USAGE);
}

static void check_err_has(ctest_t *test, const char *needle) {
    FILE *reader = fopen(err_file, "rb");
    char text[192];
    size_t used;
    CHECK(test, reader != NULL);
    used = fread(text, 1u, sizeof text - 1u, reader);
    text[used] = '\0';
    CHECK(test, fclose(reader) == 0);
    CHECK(test, hands_kit_contains(text, used, needle));
}

static int32_t run_capturing_stderr(char *const words[]) {
    int saved = dup(STDERR_FILENO);
    int sink = open(err_file, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    int32_t code;
    if (saved < 0 || sink < 0) {
        if (saved >= 0) (void)close(saved);
        if (sink >= 0) (void)close(sink);
        return -1;
    }
    (void)fflush(stderr);
    (void)dup2(sink, STDERR_FILENO);
    (void)close(sink);
    code = hands_main(&work, 3, words);
    (void)fflush(stderr);
    (void)dup2(saved, STDERR_FILENO);
    (void)close(saved);
    return code;
}

static void check_cut_events_exit(ctest_t *test, char *const list_good[]) {
    static unsigned char raw_copy[4096];
    FILE *raw_file = fopen(events_file, "rb");
    size_t raw_len;
    CHECK(test, raw_file != NULL);
    raw_len = fread(raw_copy, 1u, sizeof raw_copy, raw_file);
    CHECK(test, fclose(raw_file) == 0 && raw_len > 17u);
    CHECK(test, hands_kit_write_file(events_file, (const char *)raw_copy, raw_len - 17u));
    CHECK_EQ_I64(test, run_capturing_stderr(list_good), HANDS_EXIT_DIFF);
    check_err_has(test, "bytes were not read");
}

static void check_empty_and_bad_lists(ctest_t *test, const char *same_list, const char *diff_list,
                                      char *const cmp_diff[]) {
    static const char empty_list[] = "factory-hands 1\nend 0\n";
    static const char bad_list[] = "not a list\n";
    CHECK(test, hands_kit_write_file(new_file, empty_list, strlen(empty_list)));
    CHECK_EQ_I64(test, hands_main(&work, 4, cmp_diff), HANDS_EXIT_ERROR);
    CHECK(test, hands_kit_write_file(old_file, empty_list, strlen(empty_list)));
    CHECK(test, hands_kit_write_file(new_file, diff_list, strlen(diff_list)));
    CHECK_EQ_I64(test, hands_main(&work, 4, cmp_diff), HANDS_EXIT_ERROR);
    CHECK(test, hands_kit_write_file(old_file, same_list, strlen(same_list)));
    CHECK(test, hands_kit_write_file(new_file, bad_list, strlen(bad_list)));
    CHECK_EQ_I64(test, hands_main(&work, 4, cmp_diff), HANDS_EXIT_ERROR);
}

static void check_missing_dir_error(ctest_t *test, char *const list_missing[]) {
    CHECK_EQ_I64(test, run_capturing_stderr(list_missing), HANDS_EXIT_ERROR);
    CHECK(test, access(missing_dir, F_OK) != 0);
    check_err_has(test, "cannot open folder");
}

static void t_missing_folder_and_compare_exit_codes(ctest_t *test) {
    static const char same_list[] =
        "factory-hands 1\nprogram docker set least seq 1 times 1 arguments 1 environment 0 credential no limits 0 0 0 0\n"
        " 1 a\nend 1\n";
    static const char diff_list[] =
        "factory-hands 1\nprogram docker set least seq 1 times 1 arguments 1 environment 0 credential no limits 0 0 0 0\n"
        " 1 b\nend 1\n";
    char prog[] = "factory-hands";
    char list_cmd[] = "list";
    char cmp_cmd[] = "compare";
    char *list_missing[] = {prog, list_cmd, missing_dir};
    char *list_good[] = {prog, list_cmd, temp_dir};
    char *cmp_same[] = {prog, cmp_cmd, old_file, old_file};
    char *cmp_diff[] = {prog, cmp_cmd, old_file, new_file};
    setup_files(test, same_list, diff_list);
    check_missing_dir_error(test, list_missing);
    CHECK(test, write_one_event());
    CHECK_EQ_I64(test, hands_main(&work, 3, list_good), HANDS_EXIT_OK);
    CHECK_EQ_I64(test, hands_main(&work, 4, cmp_same), HANDS_EXIT_OK);
    CHECK_EQ_I64(test, hands_main(&work, 4, cmp_diff), HANDS_EXIT_DIFF);
    check_empty_and_bad_lists(test, same_list, diff_list, cmp_diff);
    check_cut_events_exit(test, list_good);
    drop_files();
}

CTEST_SUITE("hands_words",
            {"usage_and_bad_words_give_exit_3", t_usage_and_bad_words_give_exit_3},
            {"missing_folder_and_compare_exit_codes", t_missing_folder_and_compare_exit_codes})
