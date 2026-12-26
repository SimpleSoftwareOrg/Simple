#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simrng/simrng.h"
#include "tools/lake/placereplay/src/placereplay_internal.h"

enum { WHOLE_SPEED = 1000, GAP_UP = 5, GAP_ROUND = 6, GAP_DOWN = 11 };

static const uint64_t golden_ratio = 0x9E3779B97F4A7C15u;

static bool is_whole(const placereplay_job *job) {
    return job->used.run_ms != DEMAND_UNKNOWN && job->used.processor_ms != DEMAND_UNKNOWN;
}

static uint32_t at_reference(uint32_t time_ms, uint32_t speed_milli) {
    uint64_t scaled = ((uint64_t)time_ms * speed_milli + WHOLE_SPEED - 1u) / WHOLE_SPEED;
    return scaled > DEMAND_LARGEST ? DEMAND_LARGEST : scaled & UINT32_MAX;
}

static uint64_t span_of(const placereplay_jobs *jobs) {
    return jobs->count == 0 ? 1 : jobs->rows[jobs->count - 1u].asked_ms - jobs->rows[0].asked_ms + 1u;
}

static bool lay_copy(placereplay *work, uint32_t copy, uint64_t moved_ms) {
    const placereplay_jobs *jobs = work->input->jobs;
    for (uint32_t row = 0; row < jobs->count; row++) {
        const placereplay_job *job = &jobs->rows[row];
        uint64_t since_ms = job->asked_ms - jobs->rows[0].asked_ms + moved_ms;
        if (!is_whole(job)) continue;
        if (work->count == PLACEREPLAY_JOBS) return false;
        work->laid[work->count] = (placereplay_laid){.asked_ms = jobs->rows[0].asked_ms + since_ms % span_of(jobs),
                                                     .kind = job->kind == 0 ? 0 : job->kind + copy * golden_ratio,
                                                     .number = work->count,
                                                     .row = row};
        work->count++;
    }
    return true;
}

static bool is_later(const placereplay_laid *left, const placereplay_laid *right) {
    return left->asked_ms != right->asked_ms ? left->asked_ms > right->asked_ms : left->number > right->number;
}

static void sort_laid(placereplay_laid *laid, uint32_t count) {
    for (uint32_t gap = count; gap > 1;) {
        gap = (gap * GAP_UP + GAP_ROUND) / GAP_DOWN;
        for (uint32_t index = gap; index < count; index++) {
            placereplay_laid job = laid[index];
            uint32_t place = index;
            for (; place >= gap && is_later(&laid[place - gap], &job); place -= gap) laid[place] = laid[place - gap];
            laid[place] = job;
        }
    }
}

static void put_jobs(placereplay *work) {
    for (uint32_t index = 0; index < work->count; index++) {
        const placereplay_job *job = &work->input->jobs->rows[work->laid[index].row];
        uint32_t speed_milli = work->input->machines->rows[job->machine].speed_milli;
        work->jobs[index] = (placesim_job){work->laid[index].asked_ms, job->used};
        work->jobs[index].truth.run_ms = at_reference(job->used.run_ms, speed_milli);
        work->jobs[index].truth.processor_ms = at_reference(job->used.processor_ms, speed_milli);
    }
}

static void put_machines(placereplay *work) {
    const placereplay_machines *machines = work->input->machines;
    work->largest = (demand_claim){0};
    for (uint32_t index = 0; index < machines->count; index++) {
        const placereplay_machine *row = &machines->rows[index];
        work->machines[index] = (placesim_machine){row->size, row->speed_milli, row->held_s};
        if (row->size.memory_kib > work->largest.memory_kib) work->largest.memory_kib = row->size.memory_kib;
        if (row->size.space_kib > work->largest.space_kib) work->largest.space_kib = row->size.space_kib;
    }
}

bool placereplay_lay(placereplay *work, const placereplay_input *input, uint32_t seed) {
    simrng_t random;
    simrng_seed(&random, seed);
    work->input = input;
    work->count = 0;
    for (uint32_t copy = 0; copy < input->copies; copy++) {
        uint64_t moved_ms = copy == 0 ? 0 : simrng_below(&random, span_of(input->jobs));
        if (!lay_copy(work, copy, moved_ms)) return false;
        if (copy == 0) work->left_out = input->jobs->count - work->count;
    }
    sort_laid(work->laid, work->count);
    put_jobs(work);
    put_machines(work);
    return true;
}
