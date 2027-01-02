#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "apps/factory/disk/disk_walk.h"
#include "ctest/ctest.h"

enum { BRAKE_PATH_MAX = 256, BRAKE_FILES = 400, BRAKE_STEP_MS = 5, BRAKE_LIMIT_MS = 600000, BRAKE_LONG_REST_MS = 2000 };

typedef struct brake_clock_t {
    uint64_t now_ms;
    uint64_t worked_ms;
    uint64_t rested_ms;
    uint64_t longest_ms;
    uint32_t pressure;
    uint32_t pressure_calls;
    uint32_t pressure_later;
} brake_clock_t;

extern char *mkdtemp(char *template_name);

static disk_walk_room_t brake_room;
static char brake_root[BRAKE_PATH_MAX], brake_path[BRAKE_PATH_MAX];

static uint64_t brake_now(void *ctx) {
    brake_clock_t *clock = ctx;
    clock->now_ms += BRAKE_STEP_MS;
    clock->worked_ms += BRAKE_STEP_MS;
    return clock->now_ms;
}

static void brake_rest(void *ctx, uint64_t millis) {
    brake_clock_t *clock = ctx;
    clock->now_ms += millis;
    clock->rested_ms += millis;
    if (millis > clock->longest_ms) {
        clock->longest_ms = millis;
    }
}

static uint32_t brake_pressure(void *ctx) {
    brake_clock_t *clock = ctx;
    clock->pressure_calls++;
    return clock->pressure_calls > 1u ? clock->pressure_later : clock->pressure;
}

static const disk_walk_sys_t brake_sys = {brake_now, brake_rest, brake_pressure};

static bool brake_file(int32_t index, bool make) {
    int wrote = snprintf(brake_path, sizeof brake_path, "%s/f%d", brake_root, index);
    if (wrote <= 0 || (size_t)wrote >= sizeof brake_path) {
        return false;
    }
    if (!make) {
        return unlink(brake_path) == 0;
    }
    int descriptor = open(brake_path, O_WRONLY | O_CREAT | O_EXCL, (mode_t)0600);
    return descriptor >= 0 && close(descriptor) == 0;
}

static bool brake_files(bool make) {
    bool good = true;
    for (int32_t index = 0; index < BRAKE_FILES; index++) {
        good = brake_file(index, make) && good;
    }
    return good;
}

static void brake_walk(ctest_t *test, brake_clock_t *clock) {
    disk_result_t result;
    disk_walk_cfg_t cfg = {&brake_room, &brake_sys, clock, BRAKE_LIMIT_MS};
    const char *base = getenv("TMPDIR");
    int wrote = snprintf(brake_root, sizeof brake_root, "%s/disk-brake-XXXXXX", base != NULL ? base : "/tmp");
    CHECK(test, wrote > 0 && mkdtemp(brake_root) != NULL);
    CHECK(test, brake_files(true));
    disk_walk_measure(&cfg, brake_root, &result);
    CHECK_EQ_U64(test, result.state, DISK_WHOLE);
    CHECK_EQ_U64(test, result.entries, BRAKE_FILES + 1);
    CHECK(test, brake_files(false));
    CHECK(test, rmdir(brake_root) == 0);
}

static void t_brake_calm(ctest_t *test) {
    brake_clock_t clock = {.pressure = 0u, .pressure_later = 0u};
    brake_walk(test, &clock);
    CHECK(test, clock.worked_ms >= BRAKE_FILES * BRAKE_STEP_MS);
    CHECK(test, clock.rested_ms * 10u >= clock.worked_ms * 7u);
    CHECK(test, clock.rested_ms <= clock.worked_ms);
}

static void t_brake_busy_disk(ctest_t *test) {
    brake_clock_t clock = {.pressure = 60u, .pressure_later = 60u};
    brake_walk(test, &clock);
    CHECK(test, clock.rested_ms * 10u >= clock.worked_ms * 28u);
    CHECK(test, clock.longest_ms <= BRAKE_LONG_REST_MS);
}

static void t_brake_disk_gets_busy(ctest_t *test) {
    brake_clock_t clock = {.pressure = 0u, .pressure_later = 60u};
    brake_walk(test, &clock);
    CHECK(test, clock.rested_ms >= clock.worked_ms * 2u);
    CHECK(test, clock.pressure_calls >= 2u);
    CHECK(test, clock.pressure_calls <= clock.now_ms / 1000u + 1u);
}

CTEST_SUITE("disk_walk_brake",
            {"rests_as_long_as_it_works", t_brake_calm},
            {"rests_four_times_as_long_on_a_busy_disk", t_brake_busy_disk},
            {"notices_that_the_disk_gets_busy", t_brake_disk_gets_busy})
