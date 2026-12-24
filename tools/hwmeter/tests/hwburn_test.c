#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwburn.h"

enum { TEST_UTC_MS = 5000000, TEST_HOLD_MS = 4000, TEST_MIB = 2 };

typedef struct test_world {
    int64_t steady_ms;
    int64_t self_us;
    int64_t gained_us;
    int64_t spoiled_ms;
    int64_t writes;
    int64_t writes_allowed;
    uint64_t furthest;
} test_world;

static test_world world;
static uint8_t test_memory[TEST_MIB * HWBURN_MIB];
static hwtruth test_truth;

static bool test_now(void *ctx, hwloop_now *now) {
    (void)ctx;
    world.steady_ms++;
    world.self_us += world.gained_us;
    *now = (hwloop_now){world.steady_ms, TEST_UTC_MS + world.steady_ms, world.self_us};
    return true;
}

static bool test_wait_until(void *ctx, int64_t steady_ms) {
    (void)ctx;
    world.steady_ms = steady_ms > world.steady_ms ? steady_ms : world.steady_ms;
    if (world.spoiled_ms > 0 && world.steady_ms >= world.spoiled_ms) {
        test_memory[0] = 0;
    }
    return true;
}

static const hwloop_ops test_ops = {.now = test_now, .wait_until = test_wait_until};
static char test_path[256];

static bool test_write(void *file, const void *bytes, size_t count, uint64_t offset) {
    world.writes++;
    world.furthest = offset + count > world.furthest ? offset + count : world.furthest;
    return file == &world && bytes == test_memory && count == HWBURN_MIB && world.writes <= world.writes_allowed;
}

static const hwburn test_burn = {&test_ops, NULL, test_memory, sizeof test_memory, test_path, TEST_HOLD_MS, test_write, &world};

static int64_t hwburn_test_cpu(ctest_t *test, int64_t gained_us, uint64_t amount) {
    world = (test_world){.gained_us = gained_us};
    CHECK(test, hwburn_run(&test_burn, HWTRUTH_CPU, amount, &test_truth));
    CHECK(test, test_truth.number[HWTRUTH_END_MS] - test_truth.number[HWTRUTH_START_MS] >= TEST_HOLD_MS);
    return test_truth.number[HWTRUTH_AMOUNT];
}

static void hwburn_test_cpu_paced(ctest_t *test) {
    int64_t did = hwburn_test_cpu(test, 1000, 600);
    CHECK(test, did >= 595 && did <= 605);
}

static void hwburn_test_cpu_measured(ctest_t *test) {
    CHECK_EQ_I64(test, hwburn_test_cpu(test, 400, 900), 400);
}

static void hwburn_test_disk(ctest_t *test) {
    world = (test_world){.writes_allowed = 1000};
    CHECK(test, hwburn_run(&test_burn, HWTRUTH_DISK, 50, &test_truth));
    CHECK(test, world.writes >= 199 && world.writes <= 201);
    CHECK_EQ_I64(test, test_truth.number[HWTRUTH_AMOUNT],
                 world.writes * 1024 * 1000 / (test_truth.number[HWTRUTH_END_MS] - test_truth.number[HWTRUTH_FULL_MS]));
    CHECK_EQ_U64(test, world.furthest, (uint64_t)64 * HWBURN_MIB);
    world = (test_world){.writes_allowed = 5};
    CHECK(test, !hwburn_run(&test_burn, HWTRUTH_DISK, 50, &test_truth));
}

static void hwburn_test_memory(ctest_t *test) {
    world = (test_world){0};
    CHECK(test, hwburn_run(&test_burn, HWTRUTH_MEMORY, TEST_MIB, &test_truth));
    CHECK_EQ_I64(test, test_truth.number[HWTRUTH_AMOUNT], 2048);
    CHECK_EQ_I64(test, test_truth.number[HWTRUTH_END_MS] - test_truth.number[HWTRUTH_FULL_MS], TEST_HOLD_MS + 1);
    CHECK_EQ_I64(test, TEST_UTC_MS + world.steady_ms - test_truth.number[HWTRUTH_END_MS], 300);
    world = (test_world){.spoiled_ms = 1};
    CHECK(test, hwburn_run(&test_burn, HWTRUTH_MEMORY, TEST_MIB, &test_truth));
    CHECK_EQ_I64(test, test_truth.number[HWTRUTH_AMOUNT], 2044);
}

static bool hwburn_test_there(void) {
    FILE *stream = fopen(test_path, "rb");
    return stream != NULL && fclose(stream) == 0;
}

static void hwburn_test_files(ctest_t *test) {
    const char *folder = getenv("TMPDIR");
    FILE *stream;
    (void)snprintf(test_path, sizeof test_path, "%s/hwburn_test.burn", folder == NULL ? "." : folder);
    world = (test_world){0};
    CHECK(test, hwburn_run(&test_burn, HWTRUTH_CACHE, 3, &test_truth));
    CHECK_EQ_I64(test, test_truth.number[HWTRUTH_AMOUNT], 3072);
    CHECK_EQ_I64(test, test_truth.kind, HWTRUTH_CACHE);
    CHECK(test, !hwburn_test_there());
    stream = fopen(test_path, "wb");
    CHECK(test, stream != NULL && fclose(stream) == 0);
    CHECK(test, !hwburn_run(&test_burn, HWTRUTH_TMPFS, 1, &test_truth));
    CHECK(test, hwburn_test_there());
    CHECK(test, remove(test_path) == 0);
}

static void hwburn_test_refused(ctest_t *test) {
    CHECK(test, !hwburn_run(&test_burn, HWTRUTH_CPU, 0, &test_truth));
    CHECK(test, !hwburn_run(&test_burn, HWTRUTH_CPU, HWBURN_CPU_MAX + 1, &test_truth));
    CHECK(test, !hwburn_run(&test_burn, HWTRUTH_MEMORY, TEST_MIB + 1, &test_truth));
    CHECK(test, !hwburn_run(&test_burn, HWTRUTH_TMPFS, HWBURN_MIB_MAX + 1, &test_truth));
}

CTEST_SUITE(
    "hwburn",
    {"cpu_paced", hwburn_test_cpu_paced},
    {"cpu_measured", hwburn_test_cpu_measured},
    {"disk", hwburn_test_disk},
    {"memory", hwburn_test_memory},
    {"files", hwburn_test_files},
    {"refused", hwburn_test_refused})
