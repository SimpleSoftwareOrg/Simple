#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/app/factory_places.h"
#include "apps/factory/check/hands/tests/hands_kit.h"
#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { TEST_DIR_MODE = 0700, TEST_GROUP_CAP = HANDS_KIT_GROUP_BYTES + RAWFILE_COMMIT_BYTES, TEST_PAYLOAD_MAX = 8192 };

static factory_programs test_programs;
static hands_list test_list;
static hands_list test_round;
static hands_runner test_runner;
static hands_filled test_filled;
static hands_kit_log test_log;
static posix_fs_t test_fs;
static hands_kit_args test_args;
static _Alignas(16) unsigned char test_group[TEST_GROUP_CAP];
static _Alignas(8) unsigned char test_payload[TEST_PAYLOAD_MAX];
static char test_text[HANDS_KIT_TEXT_BUF];
static unsigned char test_before[524288];
static unsigned char test_after[524288];
static char test_dir[HANDS_KIT_DIR_BUF];

static bool open_temp(void) {
    return hands_kit_make_temp_dir(test_dir, sizeof test_dir) &&
           posix_fs_open(&test_fs, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){test_dir, TEST_DIR_MODE}) == PORTS_KFS_OK;
}

static void close_temp(void) {
    static char file_path[HANDS_KIT_DIR_BUF + 32];
    posix_fs_close(&test_fs);
    (void)snprintf(file_path, sizeof file_path, "%s/events.raw", test_dir);
    (void)unlink(file_path);
    (void)rmdir(test_dir);
}

static bool put_start(uint64_t seq, const hands_kit_start_spec *spec) {
    uint32_t len = hands_kit_pack_start(test_payload, sizeof test_payload, spec);
    const hands_kit_event item = {(uint16_t)(FACTORY_TASK + 1u), RUN_PROC_START_WANTED, seq, test_payload, len};
    return len > 0u && hands_kit_log_event(&test_log, &item);
}

static bool put_plain(uint64_t seq, uint64_t run_id, const char *name) {
    const hands_kit_start_spec spec = {run_id, name, "work", NULL, &test_args};
    return put_start(seq, &spec);
}

static hands_collect_rc collect_dir_set(const char *set_name, bool append) {
    const hands_collect_args args = {
        .list = &test_list, .rows = test_programs.rows, .row_count = test_programs.row_count,
        .group_bytes = HANDS_KIT_GROUP_BYTES, .work_root = hands_work_root(), .set_name = set_name,
        .append = append, .runner = &test_runner, .filled = &test_filled, .files = posix_fs_port(&test_fs)};
    return hands_collect(&args);
}

static hands_collect_rc collect_dir(void) {
    return collect_dir_set("least", false);
}

static bool find_block(const char *name, hands_block **found) {
    size_t name_len = strlen(name);
    for (uint32_t index = 0u; index < test_list.block_count; index++) {
        hands_block *block = &test_list.blocks[index];
        if (block->program.len == name_len && memcmp(hands_span_ptr(&test_list, block->program), name, name_len) == 0) {
            *found = block;
            return true;
        }
    }
    return false;
}

static bool read_raw_bytes(unsigned char *buf, size_t cap, size_t *used) {
    static char file_path[HANDS_KIT_DIR_BUF + 32];
    FILE *file;
    (void)snprintf(file_path, sizeof file_path, "%s/events.raw", test_dir);
    file = fopen(file_path, "rb");
    if (file == NULL) return false;
    *used = fread(buf, 1u, cap, file);
    return fclose(file) == 0 && *used < cap;
}

static bool write_all_programs(void) {
    bool good = hands_kit_log_begin(&test_log, posix_fs_port(&test_fs), test_group, sizeof test_group);
    for (uint32_t index = 0u; index < FACTORY_PROGRAMS && good; index++) {
        const procd_program *row = &test_programs.rows[index];
        hands_kit_make_args(row, (uint64_t)index + 10u, 0u, &test_args);
        good = put_plain((uint64_t)index + 1u, (uint64_t)index + 10u, row->name);
    }
    return hands_kit_log_finish(&test_log) && good;
}

static void check_all_output(ctest_t *test, size_t written) {
    char digest[HANDS_DIGEST_HEX];
    static const char secret_env[] = "CUSTOM_TOKEN=secret-value";
    CHECK(test, hands_kit_contains(test_text, written, " e LC_ALL digest 6b23c0d5f35d1b11\n"));
    CHECK(test, !hands_kit_contains(test_text, written, "LC_ALL="));
    CHECK(test, !hands_kit_contains(test_text, written, "=C\n"));
    CHECK(test, !hands_env_digest(secret_env, sizeof secret_env - 1u, 12u, digest));
    CHECK_EQ_I64(test, hands_read_list(test_text, written, &test_round), HANDS_READ_OK);
    CHECK_EQ_U64(test, test_round.block_count, test_list.block_count);
}

static void t_all_programs_round_trip_and_env_names_only(ctest_t *test) {
    size_t written = 0u;
    CHECK(test, hands_default_programs(&test_programs));
    CHECK_EQ_U64(test, test_programs.row_count, FACTORY_PROGRAMS);
    CHECK(test, open_temp());
    CHECK(test, write_all_programs());
    CHECK_EQ_I64(test, collect_dir(), HANDS_COLLECT_OK);
    CHECK_EQ_U64(test, test_list.block_count, test_programs.row_count);
    CHECK(test, hands_write_list(&test_list, test_text, sizeof test_text, &written));
    check_all_output(test, written);
    close_temp();
}

static bool write_two_kills(void) {
    const procd_program *kill_row = hands_find_program(test_programs.rows, FACTORY_PROGRAMS, "docker-kill", 11u);
    bool good = kill_row != NULL && hands_kit_log_begin(&test_log, posix_fs_port(&test_fs), test_group, sizeof test_group);
    if (!good) return false;
    hands_kit_make_args(kill_row, 111u, 0u, &test_args);
    good = put_plain(47u, 111u, "docker-kill");
    hands_kit_make_args(kill_row, 222u, 0u, &test_args);
    good = good && put_plain(99u, 222u, "docker-kill");
    return hands_kit_log_finish(&test_log) && good;
}

static void check_two_kills(ctest_t *test) {
    hands_block *found = NULL;
    size_t written = 0u;
    CHECK_EQ_U64(test, test_list.block_count, 1u);
    CHECK(test, find_block("docker-kill", &found));
    CHECK_EQ_U64(test, found->times, 2u);
    CHECK_EQ_U64(test, found->seq, 47u);
    CHECK(test, hands_write_list(&test_list, test_text, sizeof test_text, &written));
    CHECK(test, hands_kit_contains(test_text, written, " v {run}\n"));
}

static void t_same_wish_in_two_runs_counts_twice(ctest_t *test) {
    CHECK(test, hands_default_programs(&test_programs));
    CHECK(test, open_temp());
    CHECK(test, write_two_kills());
    CHECK_EQ_I64(test, collect_dir(), HANDS_COLLECT_OK);
    check_two_kills(test);
    close_temp();
}

static bool write_refused_wishes(void) {
    proc_start_wanted short_head = {.run_id = 1u, .wall_limit_ms = 1000u, .program_bytes = 20u};
    const hands_kit_start_spec cred_spec = {5u, "docker-kill", "work", "secret-cred-token", &test_args};
    const hands_kit_start_spec bad_cwd_spec = {6u, "docker", "../bad", NULL, &test_args};
    const hands_kit_event short_ev = {(uint16_t)(FACTORY_TASK + 1u), RUN_PROC_START_WANTED, 5u, &short_head,
                                      sizeof short_head};
    bool good = hands_kit_log_begin(&test_log, posix_fs_port(&test_fs), test_group, sizeof test_group);
    memset(&test_args, 0, sizeof test_args);
    good = good && put_plain(1u, 5u, "no-such-program");
    good = good && put_plain(2u, 5u, "docker-kill");
    hands_kit_add_arg(&test_args, "badvalue");
    good = good && put_plain(3u, 5u, "docker-kill");
    memset(&test_args, 0, sizeof test_args);
    hands_kit_add_arg(&test_args, "5");
    good = good && put_start(4u, &cred_spec);
    memset(&test_args, 0, sizeof test_args);
    good = good && put_start(6u, &bad_cwd_spec);
    good = good && hands_kit_log_event(&test_log, &short_ev);
    return hands_kit_log_finish(&test_log) && good;
}

static void check_refused_text(ctest_t *test, size_t written) {
    CHECK(test, hands_kit_contains(test_text, written, "refused unknown-program\n"));
    CHECK(test, hands_kit_contains(test_text, written, "refused wrong-count\n"));
    CHECK(test, hands_kit_contains(test_text, written, "refused wrong-value\n"));
    CHECK(test, hands_kit_contains(test_text, written, "refused wrong-form\n"));
    CHECK(test, !hands_kit_contains(test_text, written, "secret-cred-token"));
}

static void t_refused_wishes_are_named_and_credential_hidden(ctest_t *test) {
    hands_block *found = NULL;
    size_t written = 0u;
    CHECK(test, hands_default_programs(&test_programs));
    CHECK(test, open_temp());
    CHECK(test, write_refused_wishes());
    CHECK_EQ_I64(test, collect_dir(), HANDS_COLLECT_OK);
    CHECK(test, find_block("no-such-program", &found));
    CHECK_EQ_U64(test, found->reason, HANDS_UNKNOWN_PROGRAM);
    CHECK(test, find_block("docker", &found));
    CHECK_EQ_U64(test, found->reason, HANDS_WRONG_VALUE);
    CHECK(test, hands_write_list(&test_list, test_text, sizeof test_text, &written));
    check_refused_text(test, written);
    close_temp();
}

static bool write_many_switches(uint32_t count, bool add_dup) {
    const procd_program *row = hands_find_program(test_programs.rows, FACTORY_PROGRAMS, "git-switch", 10u);
    bool good = row != NULL && hands_kit_log_begin(&test_log, posix_fs_port(&test_fs), test_group, sizeof test_group);
    for (uint32_t index = 0u; index < count && good; index++) {
        hands_kit_make_args(row, 1u, index + 1u, &test_args);
        good = put_plain((uint64_t)index + 1u, 1u, "git-switch");
    }
    if (good && add_dup) {
        hands_kit_make_args(row, 1u, 1u, &test_args);
        good = put_plain((uint64_t)count + 1u, 1u, "git-switch");
    }
    return hands_kit_log_finish(&test_log) && good;
}

static void t_limit_of_4096_with_duplicate(ctest_t *test) {
    CHECK(test, hands_default_programs(&test_programs));
    CHECK(test, open_temp());
    CHECK(test, write_many_switches(HANDS_BLOCKS_MAX, true));
    CHECK_EQ_I64(test, collect_dir(), HANDS_COLLECT_OK);
    CHECK_EQ_U64(test, test_list.block_count, HANDS_BLOCKS_MAX);
    CHECK_EQ_U64(test, test_list.blocks[0].times, 2u);
    close_temp();
}

static void t_limit_of_4097_refused(ctest_t *test) {
    CHECK(test, hands_default_programs(&test_programs));
    CHECK(test, open_temp());
    CHECK(test, write_many_switches(HANDS_BLOCKS_MAX + 1u, false));
    CHECK_EQ_I64(test, collect_dir(), HANDS_COLLECT_TOO_MANY);
    close_temp();
}

static void t_folder_bytes_are_unchanged(ctest_t *test) {
    size_t before_len = 0u;
    size_t after_len = 0u;
    CHECK(test, hands_default_programs(&test_programs));
    CHECK(test, open_temp());
    CHECK(test, hands_kit_log_begin(&test_log, posix_fs_port(&test_fs), test_group, sizeof test_group));
    memset(&test_args, 0, sizeof test_args);
    CHECK(test, put_plain(1u, 7u, "docker"));
    CHECK(test, hands_kit_log_finish(&test_log));
    CHECK(test, read_raw_bytes(test_before, sizeof test_before, &before_len));
    CHECK_EQ_I64(test, collect_dir(), HANDS_COLLECT_OK);
    CHECK(test, read_raw_bytes(test_after, sizeof test_after, &after_len));
    CHECK_EQ_MEM(test, test_after, after_len, test_before, before_len);
    close_temp();
}

static bool write_both_set_sample(void) {
    bool good = hands_kit_log_begin(&test_log, posix_fs_port(&test_fs), test_group, sizeof test_group);
    memset(&test_args, 0, sizeof test_args);
    good = good && put_plain(1u, 7u, "docker");
    good = good && put_plain(2u, 7u, "docker-2");
    hands_kit_add_arg(&test_args, "60");
    hands_kit_add_arg(&test_args, "a0123456789abcdef0123456789abcdef0123456");
    good = good && put_plain(3u, 8u, "factory-disk-watch");
    memset(&test_args, 0, sizeof test_args);
    hands_kit_add_arg(&test_args, "42");
    good = good && put_plain(4u, 9u, "gh-issue");
    memset(&test_args, 0, sizeof test_args);
    hands_kit_add_arg(&test_args, "a0123456789abcdef0123456789abcdef0123456");
    good = good && put_plain(5u, 10u, "git-push");
    return hands_kit_log_finish(&test_log) && good;
}

static void check_both_sets_text(ctest_t *test, size_t written) {
    static const char *const needles[] = {
        " set least ",
        " set all ",
        "--network=none",
        "--env-file=/data/env",
        "/work/repo/gate/toolchains/prefetched",
        "/run/factory/agy-login",
        "/data/out/1/box:/run/factory/out:ro",
        "/data/out/1/box/hosts:/etc/hosts:ro",
        "/data/out/2/box:/run/factory/out:ro",
        "/data/out/2/box/hosts:/etc/hosts:ro",
        "/data/extra-one:0:1",
        "/data/bare",
        "owner:\"owner\",name:\"repo\""};
    for (uint32_t idx = 0u; idx < sizeof needles / sizeof needles[0]; idx++) {
        CHECK(test, hands_kit_contains(test_text, written, needles[idx]));
    }
}

static void t_both_sets_switch_all_options_on(ctest_t *test) {
    const char *name = NULL;
    size_t written = 0u;
    CHECK(test, hands_programs_set(0u, &test_programs, &name));
    CHECK_EQ_STR(test, name, "least");
    CHECK(test, open_temp());
    CHECK(test, write_both_set_sample());
    CHECK_EQ_I64(test, collect_dir_set(name, false), HANDS_COLLECT_OK);
    CHECK(test, hands_programs_set(1u, &test_programs, &name));
    CHECK_EQ_STR(test, name, "all");
    CHECK_EQ_I64(test, collect_dir_set(name, true), HANDS_COLLECT_OK);
    CHECK_EQ_U64(test, test_list.block_count, 10u);
    CHECK(test, hands_write_list(&test_list, test_text, sizeof test_text, &written));
    check_both_sets_text(test, written);
    close_temp();
}

static void t_cut_events_file_reports_unread_bytes(ctest_t *test) {
    static char file_path[HANDS_KIT_DIR_BUF + 32];
    size_t raw_len = 0u;
    CHECK(test, hands_default_programs(&test_programs));
    CHECK(test, open_temp());
    CHECK(test, hands_kit_log_begin(&test_log, posix_fs_port(&test_fs), test_group, sizeof test_group));
    memset(&test_args, 0, sizeof test_args);
    CHECK(test, put_plain(1u, 7u, "docker"));
    CHECK(test, hands_kit_log_finish(&test_log));
    CHECK(test, read_raw_bytes(test_before, sizeof test_before, &raw_len));
    (void)snprintf(file_path, sizeof file_path, "%s/events.raw", test_dir);
    CHECK(test, hands_kit_write_file(file_path, (const char *)test_before, raw_len - 17u));
    CHECK_EQ_I64(test, collect_dir(), HANDS_COLLECT_CUT);
    CHECK(test, test_runner.unread_bytes > 0u);
    close_temp();
}

CTEST_SUITE("hands_list",
            {"all_programs_round_trip_and_env_names_only", t_all_programs_round_trip_and_env_names_only},
            {"same_wish_in_two_runs_counts_twice", t_same_wish_in_two_runs_counts_twice},
            {"refused_wishes_are_named_and_credential_hidden", t_refused_wishes_are_named_and_credential_hidden},
            {"limit_of_4096_with_duplicate", t_limit_of_4096_with_duplicate},
            {"limit_of_4097_refused", t_limit_of_4097_refused},
            {"folder_bytes_are_unchanged", t_folder_bytes_are_unchanged},
            {"both_sets_switch_all_options_on", t_both_sets_switch_all_options_on},
            {"cut_events_file_reports_unread_bytes", t_cut_events_file_reports_unread_bytes})
