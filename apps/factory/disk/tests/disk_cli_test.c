#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/disk/disk_cli.h"
#include "ctest/ctest.h"

static char cli_prog[] = "factory-disk";
static char cli_cmd_size[] = "size";
static char cli_cmd_other[] = "list";
static char cli_sec_zero[] = "0";
static char cli_sec_over[] = "3601";
static char cli_sec_bad[] = "1x";
static char cli_sec_neg[] = "-1";
static char cli_sec_one[] = "1";
static char cli_sec_max[] = "3600";
static char cli_empty[] = "";
static char cli_dir_one[] = "lib";
static char cli_dir_two[] = "apps";
static char *cli_many[1004];

static void t_disk_cli_rejects_bad_words(ctest_t *test) {
    disk_args_t args;
    char *zero_words[] = {cli_prog, cli_cmd_size, cli_sec_zero, cli_dir_one};
    char *over_words[] = {cli_prog, cli_cmd_size, cli_sec_over, cli_dir_one};
    char *bad_words[] = {cli_prog, cli_cmd_size, cli_sec_bad, cli_dir_one};
    char *neg_words[] = {cli_prog, cli_cmd_size, cli_sec_neg, cli_dir_one};
    char *empty_sec[] = {cli_prog, cli_cmd_size, cli_empty, cli_dir_one};
    char *empty_dir[] = {cli_prog, cli_cmd_size, cli_sec_one, cli_empty};
    char *no_dir[] = {cli_prog, cli_cmd_size, cli_sec_one};
    char *other_cmd[] = {cli_prog, cli_cmd_other, cli_sec_one, cli_dir_one};
    CHECK(test, !disk_cli_parse(4, zero_words, &args));
    CHECK(test, !disk_cli_parse(4, over_words, &args));
    CHECK(test, !disk_cli_parse(4, bad_words, &args));
    CHECK(test, !disk_cli_parse(4, neg_words, &args));
    CHECK(test, !disk_cli_parse(4, empty_sec, &args));
    CHECK(test, !disk_cli_parse(4, empty_dir, &args));
    CHECK(test, !disk_cli_parse(3, no_dir, &args));
    CHECK(test, !disk_cli_parse(4, other_cmd, &args));
    CHECK(test, !disk_cli_parse(0, NULL, &args));
}

static void t_disk_cli_accepts_valid_words(ctest_t *test) {
    disk_args_t args = {0u, 0u, NULL};
    char *one_words[] = {cli_prog, cli_cmd_size, cli_sec_one, cli_dir_one};
    char *two_words[] = {cli_prog, cli_cmd_size, cli_sec_max, cli_dir_one, cli_dir_two};
    CHECK(test, disk_cli_parse(4, one_words, &args));
    CHECK_EQ_U64(test, args.seconds, 1u);
    CHECK_EQ_U64(test, args.dir_count, 1u);
    if (args.dirs != NULL) {
        CHECK_EQ_STR(test, args.dirs[0], "lib");
    }
    CHECK(test, disk_cli_parse(5, two_words, &args));
    CHECK_EQ_U64(test, args.seconds, 3600u);
    CHECK_EQ_U64(test, args.dir_count, 2u);
    if (args.dirs != NULL) {
        CHECK_EQ_STR(test, args.dirs[1], "apps");
    }
    cli_many[0] = cli_prog;
    cli_many[1] = cli_cmd_size;
    cli_many[2] = cli_sec_one;
    for (int32_t idx = 3; idx < 1004; idx++) {
        cli_many[idx] = cli_dir_one;
    }
    CHECK(test, disk_cli_parse(1003, cli_many, &args));
    CHECK(test, !disk_cli_parse(1004, cli_many, &args));
}

static void t_disk_cli_cleans_control_bytes(ctest_t *test) {
    char out[16];
    const char *raw = "a\tb\nc\x01\x7f\xc3\xa9z";
    size_t first = disk_cli_clean_chunk(raw, 0u, out, 6u);
    CHECK_EQ_U64(test, first, 6u);
    CHECK_EQ_MEM(test, out, first, "a?b?c?", 6u);
    size_t second = disk_cli_clean_chunk(raw, first, out, sizeof out);
    CHECK_EQ_U64(test, second, 4u);
    CHECK_EQ_MEM(test, out, second, "?\xc3\xa9z", 4u);
    CHECK_EQ_U64(test, disk_cli_clean_chunk(raw, first + second, out, sizeof out), 0u);
}

CTEST_SUITE("disk_cli",
            {"rejects_bad_words", t_disk_cli_rejects_bad_words},
            {"accepts_valid_words", t_disk_cli_accepts_valid_words},
            {"cleans_control_bytes", t_disk_cli_cleans_control_bytes})
