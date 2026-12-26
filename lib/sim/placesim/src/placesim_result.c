#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

enum { NINETY = 90, NINETY_NINE = 99, PERCENT = 100, GAP_UP = 5, GAP_ROUND = 6, GAP_DOWN = 11 };

static void sort(uint64_t *values, uint32_t count) {
    for (uint32_t gap = count; gap > 1;) {
        gap = (gap * GAP_UP + GAP_ROUND) / GAP_DOWN;
        for (uint32_t index = gap; index < count; index++) {
            uint64_t value = values[index];
            uint32_t place = index;
            for (; place >= gap && values[place - gap] > value; place -= gap) values[place] = values[place - gap];
            values[place] = value;
        }
    }
}

static uint64_t share_of(const uint64_t *sorted, uint32_t count, uint32_t percent) {
    return count == 0 ? 0 : sorted[(count * percent + PERCENT - 1u) / PERCENT - 1u];
}

static uint32_t take_answers(placesim *sim, uint32_t below_ms) {
    uint32_t count = 0;
    for (uint32_t job = 0; job < sim->plan->job_count; job++) {
        if (!sim->jobs[job].ended || sim->plan->jobs[job].truth.run_ms >= below_ms) continue;
        sim->answers[count] = sim->jobs[job].answer_ms;
        count++;
    }
    sort(sim->answers, count);
    return count;
}

static uint64_t mean_of(const uint64_t *values, uint32_t count) {
    uint64_t sum = 0;
    for (uint32_t index = 0; index < count; index++) sum += values[index];
    return count == 0 ? 0 : sum / count;
}

static uint64_t processor_use(const placesim *sim) {
    uint64_t span_ms = sim->now_ms - sim->plan->jobs[0].asked_ms;
    uint64_t used = 0;
    uint64_t cores = 0;
    for (uint32_t index = 0; index < sim->plan->machine_count; index++) {
        uint64_t size = sim->plan->machines[index].size.processor_milli;
        if (span_ms > 0) used += sim->hosts[index].busy_permille_ms / span_ms * size;
        cores += size;
    }
    return cores == 0 ? 0 : used / cores;
}

void placesim_finish(placesim *sim, placesim_result *result) {
    uint32_t count = take_answers(sim, PLACESIM_SHORT_MS);
    *result = sim->result;
    result->short_ninety_ms = share_of(sim->answers, count, NINETY);
    count = take_answers(sim, DEMAND_UNKNOWN);
    result->mean_ms = mean_of(sim->answers, count);
    result->ninety_ms = share_of(sim->answers, count, NINETY);
    result->ninety_nine_ms = share_of(sim->answers, count, NINETY_NINE);
    result->left_waiting = sim->waiting_count;
    sim->session_loads.session_stuck = placesim_sessions_stuck(sim);
    result->processor_permille = processor_use(sim);
}
