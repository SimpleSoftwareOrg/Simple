#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/disk_watch/disk_watch_cli.h"
#include "ctest/ctest.h"

static disk_watch_args_t cli_args;
static char cli_list_buf[1024];
static char cli_root_buf[1536];
static char cli_path_buf[80];
static char cli_name_buf[80];

static char cli_prog[] = "factory-disk";
static char cli_cmd[] = "watch";
static char cli_sec_zero[] = "0";
static char cli_sec_max[] = "3600";
static char cli_sec_over[] = "3601";
static char cli_sec_neg[] = "-1";
static char cli_sec_lead[] = "00";
static char cli_empty[] = "";
static char cli_none[] = "none";
static char cli_root_ok[] = "/srv/work:0:1";
static char cli_root_one[] = "/srv/one:0:0";
static char cli_root_two[] = "/srv/two:100000:1:mount:-skip";
static char cli_root_bad_floor[] = "/srv/work:100001:0";
static char cli_root_bad_depth[] = "/srv/work:0:2";
static char cli_root_rel[] = "srv/work:0:0";
static char cli_root_dotdot[] = "/a/../b:0:0";
static char cli_root_dot[] = "/a/./b:0:0";
static char cli_root_double[] = "/a//b:0:0";
static char cli_root_end[] = "/a/:0:0";
static char cli_root_top[] = "/:0:0";
static char cli_root_left_out[] = "/srv/work:0:1:mount:!own:-own:!two";
static char cli_root_left_order[] = "/srv/work:0:1:!own:mount";
static char cli_root_left_none[] = "/srv/work:0:1:!";
static char cli_root_left_deep[] = "/srv/work:0:1:!own/two";
static char cli_root_dotname[] = "/a/..b:0:1";
static char cli_root_bad_order[] = "/srv/work:0:1:-hide:mount";
static char cli_root_dup_mount[] = "/srv/work:0:1:mount:mount";
static char cli_root_empty_hide[] = "/srv/work:0:1:-";
static char cli_root_slash_hide[] = "/srv/work:0:1:-a/b";
static char cli_item_ok[] = "0-0000000000000001-1";
static char cli_item_max[] = "7-00c0ffee00c0ffee-3600";
static char cli_item_root8[] = "8-0000000000000001-1";
static char cli_item_root1[] = "1-0000000000000001-1";
static char cli_item_zero[] = "0-0000000000000000-1";
static char cli_item_upper[] = "0-000000000000000A-1";
static char cli_item_short[] = "0-000000000000001-1";
static char cli_item_long[] = "0-00000000000000001-1";
static char cli_item_trail[] = "0-0000000000000001-1.";
static char cli_item_lim0[] = "0-0000000000000001-0";
static char cli_item_lim3601[] = "0-0000000000000001-3601";
static char cli_eight_roots[8][16] = {
    "/srv/r0:0:0", "/srv/r1:0:0", "/srv/r2:0:0", "/srv/r3:0:0",
    "/srv/r4:0:0", "/srv/r5:0:0", "/srv/r6:0:0", "/srv/r7:0:0",
};

static bool cli_parse_five(char *sec, char *list, char *root) {
    char *words[] = {cli_prog, cli_cmd, sec, list, root};
    return disk_watch_cli_parse(5, words, &cli_args);
}

static void cli_build_list(uint32_t count) {
    size_t pos = 0u;
    for (uint32_t idx = 0u; idx < count; idx++) {
        int wrote = snprintf(cli_list_buf + pos, sizeof cli_list_buf - pos, "%s0-%016x-10", idx == 0u ? "" : ".", idx + 1u);
        if (wrote > 0) {
            pos += (size_t)wrote;
        }
    }
}

static void cli_build_hidden_root(uint32_t count) {
    size_t pos = 0u;
    int head = snprintf(cli_root_buf, sizeof cli_root_buf, "/srv/work:0:1");
    if (head > 0) {
        pos = (size_t)head;
    }
    for (uint32_t idx = 0u; idx < count; idx++) {
        int wrote = snprintf(cli_root_buf + pos, sizeof cli_root_buf - pos, ":-h%u", idx);
        if (wrote > 0) {
            pos += (size_t)wrote;
        }
    }
}

static void cli_check_bad_list(ctest_t *test) {
    char *const bad_lists[] = {
        cli_empty, cli_item_trail, cli_item_upper, cli_item_short, cli_item_long,
        cli_item_zero, cli_item_lim0, cli_item_lim3601, cli_item_root1, cli_item_root8,
    };
    for (uint32_t idx = 0u; idx < 10u; idx++) {
        CHECK(test, !cli_parse_five(cli_sec_zero, bad_lists[idx], cli_root_ok));
    }
}

static void t_cli_seconds_and_list_borders(ctest_t *test) {
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_ok));
    CHECK_EQ_U64(test, cli_args.seconds, 0u);
    CHECK_EQ_U64(test, cli_args.item_count, 0u);
    CHECK(test, cli_parse_five(cli_sec_max, cli_item_ok, cli_root_ok));
    CHECK_EQ_U64(test, cli_args.seconds, 3600u);
    CHECK_EQ_U64(test, cli_args.item_count, 1u);
    CHECK(test, !cli_parse_five(cli_sec_over, cli_none, cli_root_ok));
    CHECK(test, !cli_parse_five(cli_sec_neg, cli_none, cli_root_ok));
    CHECK(test, !cli_parse_five(cli_sec_lead, cli_none, cli_root_ok));
    CHECK(test, !cli_parse_five(cli_empty, cli_none, cli_root_ok));
    cli_check_bad_list(test);
}

static void t_cli_list_count_and_eight_roots(ctest_t *test) {
    char *eight_words[] = {
        cli_prog, cli_cmd, cli_sec_zero, cli_item_max,
        cli_eight_roots[0], cli_eight_roots[1], cli_eight_roots[2], cli_eight_roots[3],
        cli_eight_roots[4], cli_eight_roots[5], cli_eight_roots[6], cli_eight_roots[7],
    };
    char *nine_words[] = {
        cli_prog, cli_cmd, cli_sec_zero, cli_none,
        cli_eight_roots[0], cli_eight_roots[1], cli_eight_roots[2], cli_eight_roots[3],
        cli_eight_roots[4], cli_eight_roots[5], cli_eight_roots[6], cli_eight_roots[7],
        cli_root_one,
    };
    char *no_roots[] = {cli_prog, cli_cmd, cli_sec_zero, cli_none};
    cli_build_list(32u);
    CHECK(test, cli_parse_five(cli_sec_zero, cli_list_buf, cli_root_ok));
    CHECK_EQ_U64(test, cli_args.item_count, 32u);
    cli_build_list(33u);
    CHECK(test, !cli_parse_five(cli_sec_zero, cli_list_buf, cli_root_ok));
    CHECK(test, !disk_watch_cli_parse(4, no_roots, &cli_args));
    CHECK(test, disk_watch_cli_parse(12, eight_words, &cli_args));
    CHECK_EQ_U64(test, cli_args.root_count, 8u);
    CHECK_EQ_U64(test, cli_args.items[0].root, 7u);
    CHECK_EQ_U64(test, cli_args.items[0].number, 0x00c0ffee00c0ffeeULL);
    CHECK_EQ_U64(test, cli_args.items[0].limit_sec, 3600u);
    CHECK(test, !disk_watch_cli_parse(13, nine_words, &cli_args));
}

static void cli_check_bad_roots(ctest_t *test) {
    static char *const bad[] = {
        cli_root_bad_floor,
        cli_root_bad_depth,
        cli_root_rel,
        cli_root_dotdot,
        cli_root_double,
        cli_root_left_order,
        cli_root_left_none,
        cli_root_left_deep,
        cli_root_end,
        cli_root_dot,
        cli_root_bad_order,
        cli_root_dup_mount,
        cli_root_empty_hide,
        cli_root_slash_hide,
    };
    for (uint32_t idx = 0u; idx < sizeof bad / sizeof bad[0]; idx++) {
        CHECK(test, !cli_parse_five(cli_sec_zero, cli_none, bad[idx]));
    }
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_top));
}

static void t_cli_root_options_and_lengths(ctest_t *test) {
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_two));
    CHECK(test, cli_args.roots[0].mount_only);
    CHECK_EQ_U64(test, cli_args.roots[0].floor_bytes, 100000ULL * 1073741824ULL);
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_dotname));
    cli_check_bad_roots(test);
    cli_build_hidden_root(16u);
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_buf));
    CHECK_EQ_U64(test, cli_args.hidden_count, 16u);
    cli_build_hidden_root(17u);
    CHECK(test, !cli_parse_five(cli_sec_zero, cli_none, cli_root_buf));
}

static void cli_check_usage_clean(ctest_t *test) {
    const char *usage = disk_watch_usage_line();
    CHECK(test, usage != NULL && strstr(usage, "watch") != NULL);
    CHECK(test, strstr(usage, "srv/work") == NULL && strstr(usage, cli_item_upper) == NULL);
}

static void t_cli_path_name_max_and_usage(ctest_t *test) {
    memset(cli_path_buf, 'p', 64u);
    cli_path_buf[0] = '/';
    memcpy(cli_path_buf + 64u, ":0:0", 5u);
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_path_buf));
    memset(cli_path_buf, 'p', 65u);
    cli_path_buf[0] = '/';
    memcpy(cli_path_buf + 65u, ":0:0", 5u);
    CHECK(test, !cli_parse_five(cli_sec_zero, cli_none, cli_path_buf));
    memset(cli_name_buf, 'n', 64u);
    cli_name_buf[64] = '\0';
    CHECK(test, snprintf(cli_root_buf, sizeof cli_root_buf, "/srv/work:0:1:-%s", cli_name_buf) > 0);
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_buf));
    memset(cli_name_buf, 'n', 65u);
    cli_name_buf[65] = '\0';
    CHECK(test, snprintf(cli_root_buf, sizeof cli_root_buf, "/srv/work:0:1:-%s", cli_name_buf) > 0);
    CHECK(test, !cli_parse_five(cli_sec_zero, cli_none, cli_root_buf));
    cli_check_usage_clean(test);
}

static void t_cli_pinned_numbers_and_hidden(ctest_t *test) {
    uint64_t first = disk_watch_fnv1a("/srv/work", 9u, "alpha", 5u);
    uint64_t second = disk_watch_fnv1a("/data/store", 11u, "box-01", 6u);
    CHECK_EQ_U64(test, first, 0x1432800717d60c5aULL);
    CHECK_EQ_U64(test, second, 0x277461c632811066ULL);
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_two));
    CHECK(test, disk_watch_is_hidden(&cli_args, 0u, "skip", 4u));
    CHECK(test, !disk_watch_is_hidden(&cli_args, 0u, "skip2", 5u));
    CHECK(test, !disk_watch_is_hidden(&cli_args, 1u, "skip", 4u));
}

static void t_cli_left_out_is_not_hidden(ctest_t *test) {
    CHECK(test, cli_parse_five(cli_sec_zero, cli_none, cli_root_left_out));
    CHECK_EQ_U64(test, cli_args.hidden_count, 3u);
    CHECK(test, disk_watch_is_left_out(&cli_args, 0u, "own", 3u));
    CHECK(test, disk_watch_is_left_out(&cli_args, 0u, "two", 3u));
    CHECK(test, !disk_watch_is_left_out(&cli_args, 0u, "owner", 5u));
    CHECK(test, !disk_watch_is_left_out(&cli_args, 1u, "own", 3u));
    CHECK(test, disk_watch_is_hidden(&cli_args, 0u, "own", 3u));
    CHECK(test, !disk_watch_is_hidden(&cli_args, 0u, "two", 3u));
}

CTEST_SUITE("disk_watch_cli",
            {"left_out_is_not_hidden", t_cli_left_out_is_not_hidden},
            {"seconds_and_list_borders", t_cli_seconds_and_list_borders},
            {"list_count_and_eight_roots", t_cli_list_count_and_eight_roots},
            {"root_options_and_lengths", t_cli_root_options_and_lengths},
            {"path_name_max_and_usage", t_cli_path_name_max_and_usage},
            {"pinned_numbers_and_hidden", t_cli_pinned_numbers_and_hidden})
