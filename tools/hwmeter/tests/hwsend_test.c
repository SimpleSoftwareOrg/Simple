#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwstore.h"
#include "tools/hwmeter/tests/hwfolder.h"
#include "tools/hwmeter/tests/hwhub.h"
#include "tools/hwmeter/tests/hwtree.h"

enum { TEST_STARTED_MS = 7300, TEST_UTC_MS = 1000000, TEST_WAITS = 64, TEST_WORDS = 6, TEST_TRIES = 64 };

typedef struct test_ask {
    int64_t at_ms;
    const char *wish;
    bool used;
} test_ask;

typedef struct test_world {
    int64_t steady_ms;
    int64_t utc_base_ms;
    int64_t stop_ms;
    int64_t gone_ms;
    int64_t last_wait_ms;
    bool keep_waits;
    uint32_t waits;
    uint32_t fast_waits;
    uint32_t slow_waits;
    uint32_t seen_tries;
    uint32_t complaints;
    int64_t wait_at[TEST_WAITS];
    int64_t try_at[TEST_TRIES];
    char complaint[128];
    test_ask asks[2];
} test_world;

static test_world world;
static hwhub hub;
static hwloop test_loop;
static hwsend test_send;
static hwstore test_store;
static char test_usage[128];
static char test_words[TEST_WORDS][128];
static char test_saved[4096];

static bool test_now(void *ctx, hwloop_now *now) {
    (void)ctx;
    *now = (hwloop_now){world.steady_ms, world.utc_base_ms + world.steady_ms, world.steady_ms * 4};
    return true;
}

static void test_note_tries(void) {
    if (hub.tries > world.seen_tries && world.seen_tries < TEST_TRIES) {
        world.try_at[world.seen_tries] = world.steady_ms;
        world.seen_tries = hub.tries;
    }
}

static void test_note_wait(int64_t steady_ms) {
    int64_t span = world.waits > 0u ? steady_ms - world.last_wait_ms : 0;
    if (world.keep_waits && world.waits < TEST_WAITS) {
        world.wait_at[world.waits] = steady_ms;
    }
    world.fast_waits += span == 100 ? 1u : 0u;
    world.slow_waits += span == 1000 ? 1u : 0u;
    world.last_wait_ms = steady_ms;
    world.waits++;
}

static bool test_wait_until(void *ctx, int64_t steady_ms) {
    (void)ctx;
    test_note_tries();
    world.steady_ms = steady_ms;
    test_note_wait(steady_ms);
    for (size_t index = 0; index < 2; index++) {
        if (!world.asks[index].used && world.asks[index].wish != NULL && steady_ms >= world.asks[index].at_ms) {
            hub.wish = world.asks[index].wish;
            world.asks[index].used = true;
        }
    }
    if (steady_ms >= world.gone_ms) {
        hub.is_there = false;
    }
    (void)snprintf(test_usage, sizeof test_usage, "usage_usec %lld\nnr_periods 0\nnr_throttled 0\n", (long long)steady_ms * 1500);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", test_usage);
    hwtree_space("/first", (hwspace){1000000, steady_ms, {8, 0}});
    return true;
}

static bool test_complain(void *ctx, core_str_t text) {
    (void)ctx;
    (void)snprintf(world.complaint, sizeof world.complaint, "%s", text.ptr);
    world.complaints++;
    return true;
}

static bool test_stopping(void *ctx) {
    (void)ctx;
    return world.steady_ms >= world.stop_ms;
}

static const hwloop_ops test_ops = {.now = test_now, .wait_until = test_wait_until, .complain = test_complain, .stopping = test_stopping};

static bool test_open_folder(void *ctx, const char *path, ports_kfs_t *folder) {
    (void)ctx;
    *folder = hwfolder_open();
    return strcmp(path, "out") == 0;
}

static void hwsend_test_begin(int64_t stop_ms) {
    memset(&world, 0, sizeof world);
    memset(&hub, 0, sizeof hub);
    world.steady_ms = TEST_STARTED_MS;
    world.utc_base_ms = TEST_UTC_MS;
    world.stop_ms = stop_ms;
    world.gone_ms = INT64_MAX;
    world.keep_waits = true;
    hub.is_there = true;
    hub.takes = true;
    memset(&test_loop.heat, 0, sizeof test_loop.heat);
    test_loop.ops = &test_ops;
    test_loop.reader.ops = &hwtree_ops;
    test_send.loop = &test_loop;
    test_send.sys = &hwhub_sys;
    test_send.sys_context = &hub;
    test_store.open_folder = test_open_folder;
    hwtree_host();
    hwtree_space("/first", (hwspace){1000000, TEST_STARTED_MS, {8, 0}});
}

static int hwsend_test_run(int count, const char *machine, const char *place) {
    const char *const words[TEST_WORDS] = {"hwmeter", "send", machine, place, "/work/box", "/first"};
    char *arguments[TEST_WORDS + 1];
    for (size_t index = 0; index < TEST_WORDS; index++) {
        (void)snprintf(test_words[index], sizeof test_words[index], "%s", words[index]);
        arguments[index] = test_words[index];
    }
    arguments[TEST_WORDS] = test_words[TEST_WORDS - 1];
    return hwsend_main(count, arguments, &test_send);
}

static void hwsend_test_line(ctest_t *test, uint32_t index, int64_t steady_ms, uint32_t span_ms) {
    CHECK_EQ_I64(test, hub.line[index].at_ms, world.utc_base_ms + steady_ms);
    CHECK_EQ_U64(test, hub.line[index].span_ms, span_ms);
    CHECK_EQ_I64(test, hub.line[index].value[HWLINE_CPU_OURS], 1500);
    CHECK_EQ_I64(test, hub.line[index].value[HWLINE_SELF_CPU_US], 4000);
}

static void hwsend_test_pace_changes(ctest_t *test) {
    hwsend_test_begin(13000);
    world.asks[0] = (test_ask){9000, "pace 100 2\n", false};
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, hub.wrong, 0);
    CHECK_EQ_U64(test, hub.count, 22);
    hwsend_test_line(test, 0, 9000, 1000);
    for (uint32_t index = 1; index <= 20; index++) {
        hwsend_test_line(test, index, 9000 + (int64_t)index * 100, 100);
    }
    hwsend_test_line(test, 21, 12000, 1000);
}

static void hwsend_test_shorter_wins(ctest_t *test) {
    hwsend_test_begin(13000);
    world.asks[0] = (test_ask){9000, "pace 100 1800\n", false};
    world.asks[1] = (test_ask){9300, "pace 100 1\n", false};
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, hub.count, 16);
    hwsend_test_line(test, 0, 9000, 1000);
    for (uint32_t index = 1; index <= 13; index++) {
        hwsend_test_line(test, index, 9000 + (int64_t)index * 100, 100);
    }
    hwsend_test_line(test, 14, 11000, 700);
    hwsend_test_line(test, 15, 12000, 1000);
}

static void hwsend_test_ends_by_itself(ctest_t *test) {
    static const int64_t first[7] = {9000, 10500, 12500, 16500, 24500, 40500, 72500};
    hwsend_test_begin(1812000);
    world.keep_waits = false;
    world.asks[0] = (test_ask){9000, "pace 100 1800\n", false};
    world.gone_ms = 9500;
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    test_note_tries();
    CHECK_EQ_U64(test, world.fast_waits, 18000);
    CHECK_EQ_U64(test, hub.count, 5);
    CHECK_EQ_U64(test, hub.tries, 35);
    for (size_t index = 0; index < 7; index++) {
        CHECK_EQ_I64(test, world.try_at[index], first[index]);
    }
    for (size_t index = 7; index < 35; index++) {
        CHECK_EQ_I64(test, world.try_at[index], 72500 + (int64_t)(index - 6) * 60000);
    }
}

static void hwsend_test_bad_wish(ctest_t *test) {
    static const char *const bad[8] = {
        "pace 100 0\n",
        "pace 100 1801\n",
        "pace 200 5\n",
        "pace 100\n",
        "pace 100 5 \n",
        "PACE 100 5\n",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n",
        "\n",
    };
    for (size_t index = 0; index < 8; index++) {
        hwsend_test_begin(12000);
        world.asks[0] = (test_ask){9000, bad[index], false};
        CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
        CHECK_EQ_U64(test, hub.count, 3);
        CHECK_EQ_U64(test, hub.line[0].span_ms, 1000);
        CHECK_EQ_U64(test, hub.line[1].span_ms, 1000);
        CHECK_EQ_U64(test, hub.line[2].span_ms, 1000);
    }
}

static void hwsend_test_wish_in_pieces(ctest_t *test) {
    hwsend_test_begin(13000);
    hub.piece = 64;
    world.asks[0] = (test_ask){9000, "pace 100 2\n", false};
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, hub.count, 22);
    hwsend_test_begin(15000);
    hub.piece = 3;
    world.asks[0] = (test_ask){9000, "pace 100 2\n", false};
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, hub.count, 24);
    hwsend_test_line(test, 4, 12100, 100);
    hwsend_test_line(test, 23, 14000, 100);
    hwsend_test_begin(22000);
    hub.piece = 1;
    world.asks[0] = (test_ask){9000, "pace 100 2\n", false};
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, hub.count, 31);
    hwsend_test_line(test, 11, 19100, 100);
    hwsend_test_line(test, 30, 21000, 100);
}

static void hwsend_test_folders_once(ctest_t *test) {
    hwsend_test_begin(13000);
    world.asks[0] = (test_ask){9000, "pace 100 2\n", false};
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    for (uint32_t index = 0; index <= 9; index++) {
        CHECK_EQ_I64(test, hub.line[index].value[HWLINE_DISK0_FREE_KIB], 9000);
    }
    for (uint32_t index = 10; index <= 19; index++) {
        CHECK_EQ_I64(test, hub.line[index].value[HWLINE_DISK0_FREE_KIB], 10000);
    }
    CHECK_EQ_I64(test, hub.line[20].value[HWLINE_DISK0_FREE_KIB], 11000);
    CHECK_EQ_I64(test, hub.line[21].value[HWLINE_DISK0_FREE_KIB], 12000);
}

static void hwsend_test_source(ctest_t *test) {
    uint8_t zeros[sizeof hub.source.version] = {0};
    hwsend_test_begin(13000);
    world.asks[0] = (test_ask){9000, "pace 100 2\n", false};
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, hub.sources, 1);
    CHECK_EQ_U64(test, hub.source.source, 1);
    CHECK_EQ_U64(test, hub.source.machine, 3);
    CHECK_EQ_U64(test, hub.source.starts, 1007300);
    CHECK_EQ_I64(test, hub.source.clock_us, 7300000);
    CHECK_EQ_STR(test, hub.program, "hwmeter");
    CHECK(test, memcmp(hub.source.version, zeros, sizeof zeros) == 0);
    CHECK_EQ_U64(test, hub.wrong, 0);
    CHECK_EQ_I64(test, hub.line[0].at_ms, 1009000);
}

static void hwsend_test_away(ctest_t *test) {
    int64_t expected[13];
    hwsend_test_begin(20000);
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.waits, 13);
    memcpy(expected, world.wait_at, sizeof expected);
    hwsend_test_begin(20000);
    hub.takes = false;
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.waits, 13);
    CHECK(test, memcmp(expected, world.wait_at, sizeof expected) == 0);
    hwsend_test_begin(20000);
    hub.is_there = false;
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.waits, 13);
    CHECK(test, memcmp(expected, world.wait_at, sizeof expected) == 0);
    CHECK_EQ_U64(test, hub.tries, 4);
}

static int hwsend_test_keep(void) {
    static char words[5][16] = {"hwmeter", "keep", "box", "out", "/work/box"};
    char *arguments[5] = {words[0], words[1], words[2], words[3], words[4]};
    return hwstore_main(5, arguments, &test_loop, &test_store);
}

static void hwsend_test_keep_beside(ctest_t *test) {
    static const char file[] = "hw1s-20260101T120009000.csv";
    hwsend_test_begin(20000);
    world.utc_base_ms = HWFOLDER_START_S * INT64_C(1000);
    CHECK_EQ_I64(test, hwsend_test_keep(), HWPRINT_DONE);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 11);
    (void)snprintf(test_saved, sizeof test_saved, "%s", hwfolder_text(file));
    hwsend_test_begin(12000);
    world.asks[0] = (test_ask){9000, "pace 100 1800\n", false};
    world.gone_ms = 9500;
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_DONE);
    CHECK_EQ_I64(test, test_loop.pace_ms, 100);
    hwsend_test_begin(20000);
    world.utc_base_ms = HWFOLDER_START_S * INT64_C(1000);
    CHECK_EQ_I64(test, hwsend_test_keep(), HWPRINT_DONE);
    CHECK_EQ_I64(test, hwfolder_count(HWNAME_SECONDS).lines, 11);
    CHECK_EQ_STR(test, hwfolder_text(file), test_saved);
}

static void hwsend_test_refused(ctest_t *test, const char *machine, const char *place, const char *said) {
    hwsend_test_begin(12000);
    CHECK_EQ_I64(test, hwsend_test_run(6, machine, place), HWPRINT_REFUSED);
    CHECK_EQ_U64(test, world.complaints, 1);
    CHECK(test, strstr(world.complaint, said) != NULL);
}

static void hwsend_test_bad_words(ctest_t *test) {
    static char long_place[109];
    memset(long_place, 'a', 108);
    hwsend_test_refused(test, "0", "hub.sock", "number");
    hwsend_test_refused(test, "4294967296", "hub.sock", "number");
    hwsend_test_refused(test, "box", "hub.sock", "number");
    hwsend_test_refused(test, "3", "", "SOCKET");
    hwsend_test_refused(test, "3", long_place, "SOCKET");
    hwsend_test_begin(12000);
    CHECK_EQ_I64(test, hwsend_test_run(8, "3", "hub.sock"), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "usage") != NULL);
    hwsend_test_begin(12000);
    world.utc_base_ms = -TEST_STARTED_MS;
    CHECK_EQ_I64(test, hwsend_test_run(6, "3", "hub.sock"), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "clock") != NULL);
}

CTEST_SUITE(
    "hwsend",
    {"the_pace_changes_and_comes_back", hwsend_test_pace_changes},
    {"a_shorter_wish_wins", hwsend_test_shorter_wins},
    {"the_fast_pace_ends_by_itself", hwsend_test_ends_by_itself},
    {"a_line_that_is_no_wish_is_passed_over", hwsend_test_bad_wish},
    {"a_wish_in_pieces", hwsend_test_wish_in_pieces},
    {"folders_are_asked_once_a_second", hwsend_test_folders_once},
    {"the_source_is_told", hwsend_test_source},
    {"a_collector_that_is_away_changes_nothing", hwsend_test_away},
    {"keep_is_as_before_beside_it", hwsend_test_keep_beside},
    {"bad_words_are_refused", hwsend_test_bad_words})
