#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/growthrule/growthrule.h"

growthrule_rule growthrule_usual(void) {
    static const growthrule_rule usual = {.short_ms = 60000, .enough_ms = 20000, .minutes = 60, .least_jobs = 10};
    return usual;
}

static uint64_t plus(uint64_t left, uint64_t right) {
    return left <= UINT64_MAX - right ? left + right : UINT64_MAX;
}

static void join(growthrule_waits *sum, const growthrule_waits *more) {
    sum->jobs = plus(sum->jobs, more->jobs);
    sum->wait_ms = plus(sum->wait_ms, more->wait_ms);
    for (uint32_t index = 0; index < GROWTHRULE_DIMENSIONS; index++) {
        sum->held_ms[index] = plus(sum->held_ms[index], more->held_ms[index]);
    }
}

void growthrule_add_job(growthrule_waits *waits, const growthrule_job *job, uint64_t now_ms) {
    uint64_t until_ms = job->started_ms != GROWTHRULE_NOT_STARTED ? job->started_ms : now_ms;
    growthrule_waits one = {.jobs = 1};
    if (!job->fits_empty) return;
    one.wait_ms = until_ms > job->asked_ms ? until_ms - job->asked_ms : 0;
    for (uint32_t index = 0; index < GROWTHRULE_DIMENSIONS; index++) one.held_ms[index] = job->held_ms[index];
    join(waits, &one);
}

static growthrule_dimension largest_of(const uint64_t *held_ms) {
    growthrule_dimension largest = GROWTHRULE_NO_DIMENSION;
    uint64_t most_ms = 0;
    for (growthrule_dimension dimension = GROWTHRULE_MEMORY; dimension < GROWTHRULE_NO_DIMENSION; dimension++) {
        if (held_ms[dimension] <= most_ms) continue;
        most_ms = held_ms[dimension];
        largest = dimension;
    }
    return largest;
}

static bool is_short(const growthrule_rule *rule, const growthrule_waits *sum, growthrule_verdict before) {
    uint64_t mean_ms = sum->wait_ms / sum->jobs;
    uint64_t rounded_up_ms = mean_ms + (sum->wait_ms % sum->jobs != 0 ? 1u : 0u);
    return rounded_up_ms > rule->short_ms || (before == GROWTHRULE_SHORT && mean_ms >= rule->enough_ms);
}

growthrule_now growthrule_now_of(const growthrule_rule *rule, const growthrule_hour *hour, growthrule_verdict before) {
    growthrule_now now = {.dimension = GROWTHRULE_NO_DIMENSION, .booked_milli = hour->booked_milli};
    growthrule_waits sum = hour->waiting;
    if (hour->count < rule->minutes) return now;
    for (uint32_t minute = 0; minute < rule->minutes; minute++) join(&sum, &hour->minutes[minute]);
    now.jobs = sum.jobs;
    if (sum.jobs == 0 || sum.jobs < rule->least_jobs) return now;
    now.mean_ms = sum.wait_ms / sum.jobs;
    now.verdict = GROWTHRULE_ENOUGH;
    if (is_short(rule, &sum, before)) {
        now.verdict = GROWTHRULE_SHORT;
        now.dimension = largest_of(sum.held_ms);
    }
    return now;
}
