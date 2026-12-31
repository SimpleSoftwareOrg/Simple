#include "ctest/ctest.h"
#include "lib/drv/rootload/src/rootload_internal.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum { SECOND_MS = 1000, BEGAN_S = 1000, RESTART_MS = 1000, WINDOW_MS = 800000, STARTS_MOST = 8, STARTS_KEPT = 64, HOURS_MS = 14400000, DISK_BYTES = 16384 };
enum { FILES = 2, FILE_BYTES = 256, LAST_PERIOD_S = 40, FULL_S = 600 };

typedef struct trouble {
    uint64_t until_ms;
    uint64_t looks_clear_each_ms;
    bool is_full_disk;
} trouble;

static simclock_t sim;
static simfs_t disk;
static _Alignas(16) unsigned char bytes[DISK_BYTES];
static uint64_t starts[STARTS_KEPT];
static uint32_t start_count;
static uint32_t most_in_window;
static uint32_t early_ends;
static bool disk_works;

static uint64_t now_ms(void) {
    const ports_clock_t clock = simclock_port(&sim);
    return clock.ops->now_ms(clock.ctx);
}

static bool goes_on(void *context) {
    (void)context;
    return false;
}

static void nap(uint32_t milliseconds) {
    simclock_advance(&sim, milliseconds);
}

static bool looks_clear(const trouble *here) {
    if (now_ms() >= here->until_ms) return true;
    return here->looks_clear_each_ms > 0 && (now_ms() / here->looks_clear_each_ms) % 2u == 1u;
}

static void fill_the_disk(const trouble *here) {
    const simfs_fault_t full = {.kind = SIMFS_FAULT_NO_SPACE, .arg = 0};
    const simfs_fault_t none = {.kind = SIMFS_FAULT_NONE};
    disk_works = simfs_fault(&disk, here->is_full_disk && !looks_clear(here) ? &full : &none) && disk_works;
}

static bool is_clear(const trouble *here) {
    const ports_kfs_t data = simfs_port(&disk);
    fill_the_disk(here);
    return (here->is_full_disk || looks_clear(here)) && rootload_may_end_early(&data, now_ms() / SECOND_MS);
}

static void note_start(void) {
    uint32_t in_window = 1;
    for (uint32_t back = 1; back <= start_count && back < STARTS_KEPT; back++) {
        if (starts[(start_count - back) % STARTS_KEPT] + WINDOW_MS > now_ms()) in_window++;
    }
    starts[start_count++ % STARTS_KEPT] = now_ms();
    if (in_window > most_in_window) most_in_window = in_window;
}

static void begin(void) {
    simclock_init(&sim, (uint64_t)BEGAN_S * SECOND_MS);
    disk_works = simfs_init(&disk, (simfs_storage){bytes, sizeof bytes}, FILES, FILE_BYTES);
    start_count = 0;
    early_ends = 0;
    most_in_window = 0;
}

static bool ends_early(const trouble *here) {
    const root_world world = {.stopping = goes_on, .mono = simclock_port(&sim)};
    const rootload_rest rest = {.world = &world, .sleep = nap, .until_ms = now_ms() + ROOTLOAD_REST_MS};
    while (rootload_rest_looks(&rest)) {
        if (is_clear(here)) return true;
    }
    return false;
}

static uint64_t serves_after(trouble here) {
    note_start();
    while (now_ms() < here.until_ms) {
        if (ends_early(&here)) early_ends++;
        nap(RESTART_MS);
        note_start();
    }
    return now_ms() - here.until_ms;
}

static uint64_t from_now(uint64_t seconds) {
    return now_ms() + seconds * SECOND_MS;
}

static void t_a_lock_that_is_free_after_three_seconds(ctest_t *test) {
    begin();
    CHECK(test, serves_after((trouble){.until_ms = from_now(3)}) <= 2u * SECOND_MS);
    CHECK(test, serves_after((trouble){.until_ms = from_now(3)}) <= 2u * SECOND_MS);
    CHECK_EQ_U64(test, early_ends, 2);
    CHECK(test, disk_works && most_in_window <= STARTS_MOST);
}

static void t_room_after_ten_minutes_of_a_full_disk(ctest_t *test) {
    begin();
    CHECK(test, serves_after((trouble){.until_ms = from_now(FULL_S), .is_full_disk = true}) <= 3u * SECOND_MS);
    CHECK(test, disk_works && most_in_window <= STARTS_MOST);
}

static void check_the_edge(ctest_t *test, uint64_t period_ms, bool is_full_disk) {
    begin();
    const trouble here = {.until_ms = now_ms() + HOURS_MS, .looks_clear_each_ms = period_ms, .is_full_disk = is_full_disk};
    CHECK(test, serves_after(here) <= ROOTLOAD_REST_MS + RESTART_MS);
    CHECK(test, disk_works && most_in_window <= STARTS_MOST);
}

static void t_a_trouble_at_the_edge_never_makes_the_ninth_start(ctest_t *test) {
    for (uint64_t period = 1; period <= LAST_PERIOD_S; period++) {
        check_the_edge(test, period * SECOND_MS, false);
        check_the_edge(test, period * SECOND_MS, true);
    }
}

CTEST_SUITE("rootload_early",
            {"a_lock_that_is_free_after_three_seconds", t_a_lock_that_is_free_after_three_seconds},
            {"room_after_ten_minutes_of_a_full_disk", t_room_after_ten_minutes_of_a_full_disk},
            {"a_trouble_at_the_edge_never_makes_the_ninth_start", t_a_trouble_at_the_edge_never_makes_the_ninth_start})
