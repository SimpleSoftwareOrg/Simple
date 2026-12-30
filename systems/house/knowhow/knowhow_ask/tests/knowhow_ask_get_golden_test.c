#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

enum { GOLDEN_GET_ROOM = 4096 };

static const int64_t golden_get_day_us = 86400000000;

static const char golden_get_alpha[] =
    "{\"title\":\"Opening the bar\",\"body\":\"\xd0\x96\xd0\xb8\xd1\x80 and coffee.\","
    "\"steps\":[\"Unlock\",\"Warm up\"],\"tags\":[\"bar\",\"Cash\"],\"category\":3}";
static const char golden_get_beta[] =
    "{\"title\":\"Till count\",\"body\":\"Count coins twice.\",\"tags\":[\"door\"],\"category\":5}";
static const char golden_get_gamma[] =
    "{\"title\":\"Old guide\",\"body\":\"Archive till note.\",\"category\":7}";
static const char golden_get_secret[] =
    "{\"title\":\"Safe notes\",\"body\":\"Key inside.\",\"access\":\"owners\",\"category\":3}";

static char golden_get_asked[256];
static char golden_get_expected[GOLDEN_GET_ROOM];
static uint32_t golden_get_ids[4];

static bool knowhow_ask_get_golden_reply_is(uint16_t tool, uint32_t person, const char *args, const char *expected) {
    bool is_error = false;
    const char *reply = NULL;
    if (knowhow_ask_bench_ask_as(tool, person, args) != EVTEST_OK) return false;
    reply = knowhow_ask_bench_reply(&is_error);
    return !is_error && reply != NULL && strcmp(reply, expected) == 0;
}

static bool knowhow_ask_get_golden_seed(void) {
    if (!knowhow_ask_bench_reset()) return false;
    golden_get_ids[0] = bench_create(golden_get_alpha);
    golden_get_ids[1] = bench_create(golden_get_beta);
    golden_get_ids[2] = bench_create(golden_get_gamma);
    golden_get_ids[3] = bench_create(golden_get_secret);
    return golden_get_ids[0] != 0u && golden_get_ids[1] != 0u && golden_get_ids[2] != 0u && golden_get_ids[3] != 0u;
}

static bool knowhow_ask_get_golden_link(uint32_t article, uint32_t target) {
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u,\"target\":%u}", article, target);
    return knowhow_ask_bench_ask(KNOWHOW_TOOL_LINK, golden_get_asked) == EVTEST_OK && knowhow_ask_bench_fold_outputs() == EVTEST_OK;
}

static bool knowhow_ask_get_golden_do(uint16_t tool, uint32_t person, uint32_t article, const char *extra) {
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u%s}", article, extra);
    return knowhow_ask_bench_ask_as(tool, person, golden_get_asked) == EVTEST_OK && knowhow_ask_bench_fold_outputs() == EVTEST_OK;
}

static void knowhow_ask_get_golden_offset_zero_middle_and_border(ctest_t *test) {
    CHECK(test, knowhow_ask_get_golden_seed());
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u,\"offset\":0}", golden_get_ids[0]);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Opening the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n"
                   "Tags: bar,Cash\nSteps:\n1. Unlock\n2. Warm up\n\n\xd0\x96\xd0\xb8\xd1\x80 and coffee.\n",
                   golden_get_ids[0]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_OWNER, golden_get_asked, golden_get_expected));
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u,\"offset\":11}", golden_get_ids[0]);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Opening the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n\n"
                   "coffee.\n",
                   golden_get_ids[0]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_STAFF, golden_get_asked, golden_get_expected));
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u,\"offset\":1}", golden_get_ids[0]);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Opening the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n\n"
                   "\xd0\xb8\xd1\x80 and coffee.\n",
                   golden_get_ids[0]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_STAFF, golden_get_asked, golden_get_expected));
}

static void knowhow_ask_get_golden_old_version(ctest_t *test) {
    bool is_error = false;
    const char *reply = NULL;
    CHECK(test, knowhow_ask_get_golden_seed());
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u,\"body\":\"Fresh text.\"}", golden_get_ids[1]);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, golden_get_asked), 2);
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u,\"version\":1}", golden_get_ids[1]);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, golden_get_asked), EVTEST_OK);
    CHECK_EQ_I64(test, bench_wanted(), EVTEST_OK);
    reply = knowhow_ask_bench_reply(&is_error);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Till count\nVersion 1 of 2, 2026-12-11 16:40 by Olga Example; category 5; staff\n"
                   "Tags: door\n\nCount coins twice.\n",
                   golden_get_ids[1]);
    CHECK(test, !is_error && reply != NULL);
    CHECK_EQ_STR(test, reply, golden_get_expected);
}

static void knowhow_ask_get_golden_owner_readers_and_links(ctest_t *test) {
    CHECK(test, knowhow_ask_get_golden_seed());
    CHECK(test, knowhow_ask_get_golden_do(KNOWHOW_TOOL_READ, BENCH_STAFF, golden_get_ids[0], ""));
    CHECK(test, knowhow_ask_get_golden_do(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, golden_get_ids[2], ""));
    CHECK(test, knowhow_ask_get_golden_link(golden_get_ids[0], golden_get_ids[3]));
    CHECK(test, knowhow_ask_get_golden_link(golden_get_ids[0], golden_get_ids[2]));
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u}", golden_get_ids[0]);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Opening the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n"
                   "Marked read for version 1: Sam Example\nSee also: %u Safe notes; %u Old guide (archived)\n"
                   "Tags: bar,Cash\nSteps:\n1. Unlock\n2. Warm up\n\n\xd0\x96\xd0\xb8\xd1\x80 and coffee.\n",
                   golden_get_ids[0], golden_get_ids[3], golden_get_ids[2]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_OWNER, golden_get_asked, golden_get_expected));
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Opening the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n"
                   "You marked version 1 read.\nSee also: %u Old guide (archived)\n"
                   "Tags: bar,Cash\nSteps:\n1. Unlock\n2. Warm up\n\n\xd0\x96\xd0\xb8\xd1\x80 and coffee.\n",
                   golden_get_ids[0], golden_get_ids[2]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_STAFF, golden_get_asked, golden_get_expected));
}

static void knowhow_ask_get_golden_checked_never_and_stale(ctest_t *test) {
    CHECK(test, knowhow_ask_get_golden_seed());
    CHECK(test, knowhow_ask_get_golden_do(KNOWHOW_TOOL_CHECK, BENCH_OWNER, golden_get_ids[0], ""));
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u}", golden_get_ids[0]);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Opening the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n"
                   "Checked 2026-12-11 by Olga Example at version 1.\n"
                   "Tags: bar,Cash\nSteps:\n1. Unlock\n2. Warm up\n\n\xd0\x96\xd0\xb8\xd1\x80 and coffee.\n",
                   golden_get_ids[0]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_OWNER, golden_get_asked, golden_get_expected));
    bench_at(bench_time_us + (int64_t)180 * golden_get_day_us);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Opening the bar\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 3; staff\n"
                   "Checked 2026-12-11 by Olga Example at version 1; stale: not checked for 180 days or more.\n"
                   "Tags: bar,Cash\nSteps:\n1. Unlock\n2. Warm up\n\n\xd0\x96\xd0\xb8\xd1\x80 and coffee.\n",
                   golden_get_ids[0]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_OWNER, golden_get_asked, golden_get_expected));
    (void)snprintf(golden_get_asked, sizeof golden_get_asked, "{\"article\":%u}", golden_get_ids[1]);
    (void)snprintf(golden_get_expected, sizeof golden_get_expected,
                   "Article %u: Till count\nVersion 1 of 1, 2026-12-11 16:40 by Olga Example; category 5; staff\n"
                   "Never checked; stale: not checked for 180 days or more.\n"
                   "Tags: door\n\nCount coins twice.\n",
                   golden_get_ids[1]);
    CHECK(test, knowhow_ask_get_golden_reply_is(KNOWHOW_TOOL_GET, BENCH_STAFF, golden_get_asked, golden_get_expected));
}

CTEST_SUITE("knowhow_ask_get_golden",
            {"offset_zero_middle_and_border", knowhow_ask_get_golden_offset_zero_middle_and_border},
            {"old_version", knowhow_ask_get_golden_old_version},
            {"owner_readers_and_links", knowhow_ask_get_golden_owner_readers_and_links},
            {"checked_never_and_stale", knowhow_ask_get_golden_checked_never_and_stale})
