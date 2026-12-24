#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/roomrule/tests/roomrule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { STEPS = 10000, SEED = 1220, MOST = 64, MEMORY = 1000000, SPACE = 4000000, SOFT = 100000, GIB = 1048576, PHASE = 40 };

typedef struct day {
    simrng_t random;
    roomrule_machine machine;
    roomrule_job jobs[MOST];
    uint32_t peaks[MOST];
    roomrule_sample samples[STEPS];
    uint32_t started;
    uint32_t refused;
    uint32_t filled;
    uint32_t heavy_started;
    uint32_t heavy_braked;
} day;

static day g_day;

static uint32_t below(uint32_t most) {
    return simrng_below(&g_day.random, most) & UINT32_MAX;
}

static demand_claim random_claim(uint32_t share) {
    return (demand_claim){below(SOFT / share), below(MEMORY / share), below(SPACE / share), below(SOFT / share), below(SOFT / share), 0};
}

static void begin_day(void) {
    simrng_seed(&g_day.random, SEED);
    g_day.machine = roomrule_plain_machine();
    g_day.machine.jobs = g_day.jobs;
    g_day.machine.size = (demand_claim){SOFT, MEMORY, SPACE, SOFT, SOFT, 0};
    g_day.machine.limits = (roomrule_limits){700000, 3000000, 200000, 1500000, ROOMRULE_WRITERS};
}

static void end_some(void) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < g_day.machine.count; index++) {
        if (below(20) == 0) continue;
        g_day.jobs[kept] = g_day.jobs[index];
        g_day.peaks[kept] = g_day.peaks[index];
        kept++;
    }
    g_day.machine.count = kept;
}

static void grow_jobs(uint32_t passed_ms) {
    for (uint32_t index = 0; index < g_day.machine.count; index++) {
        roomrule_job *job = &g_day.jobs[index];
        job->age_ms += passed_ms;
        if (job->age_ms <= ROOMRULE_YOUNG_MS) continue;
        job->used = random_claim(20);
        job->used.memory_kib = below(g_day.peaks[index] + 1);
    }
}

static void pass_time(uint32_t step) {
    uint32_t passed_ms = below(5000);
    bool calm = step / PHASE % 2 == 0;
    g_day.machine.now_ms += passed_ms;
    g_day.machine.others = random_claim(3);
    g_day.machine.memory_wait_milli = below(120);
    g_day.machine.disk_wait_milli = calm ? below(101) : below(260);
    g_day.samples[step] = (roomrule_sample){g_day.machine.now_ms, g_day.machine.disk_wait_milli};
    end_some();
    grow_jobs(passed_ms);
}

static bool claim_fits(const demand_claim *claim, const demand_claim *room) {
    bool soft = claim->disk_operations_per_s <= room->disk_operations_per_s && claim->network_kib_per_s <= room->network_kib_per_s;
    return soft && claim->processor_milli <= room->processor_milli && claim->memory_kib <= room->memory_kib && claim->space_kib <= room->space_kib;
}

static roomrule_job wanted_job(const demand_claim *room) {
    roomrule_job job = {.booked = random_claim(8), .used = roomrule_same_claim(DEMAND_UNKNOWN), .written_kib = below(2 * GIB)};
    if (below(4) == 0) job.booked.memory_kib = room->memory_kib;
    if (below(4) == 0) job.booked.space_kib = room->space_kib;
    return job;
}

static void count_start(const roomrule_answer *answer, const roomrule_job *job) {
    g_day.started++;
    if (job->booked.memory_kib == answer->room.memory_kib) g_day.filled++;
    if (job->written_kib > GIB) g_day.heavy_started++;
}

static void ask(ctest_t *test, bool closed) {
    roomrule_answer answer = roomrule_room(&g_day.machine);
    roomrule_job job = wanted_job(&answer.room);
    roomrule_start start = {job.booked.memory_kib, job.written_kib};
    roomrule_reason reason = roomrule_lets(&answer, &start);
    CHECK(test, roomrule_plain_agrees(&g_day.machine, closed, &answer));
    CHECK_EQ_U64(test, reason, roomrule_plain_lets(&g_day.machine, closed, &start));
    g_day.machine.brake = answer.brake;
    if (reason == ROOMRULE_DISK_PRESSURE) g_day.heavy_braked++;
    if (reason != ROOMRULE_OPEN || !claim_fits(&job.booked, &answer.room) || g_day.machine.count == MOST) {
        g_day.refused++;
        return;
    }
    count_start(&answer, &job);
    g_day.peaks[g_day.machine.count] = job.booked.memory_kib + job.booked.memory_kib / 4;
    g_day.jobs[g_day.machine.count++] = job;
}

static void t_ten_thousand_steps_stay_below_the_ceiling(ctest_t *test) {
    begin_day();
    for (uint32_t step = 0; step < STEPS; step++) {
        pass_time(step);
        ask(test, roomrule_plain_closed(g_day.samples, step + 1));
        CHECK(test, roomrule_plain_limits_hold(&g_day.machine));
    }
    CHECK(test, g_day.started > 1000);
    CHECK(test, g_day.refused > 1000);
    CHECK(test, g_day.filled > 100);
    CHECK(test, g_day.heavy_started > 100);
    CHECK(test, g_day.heavy_braked > 100);
}

CTEST_SUITE("roomrule_days", {"ten_thousand_steps_stay_below_the_ceiling", t_ten_thousand_steps_stay_below_the_ceiling})
