#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"

static uint64_t aged_ms(const placerule_job *job) {
    uint32_t wait_ms = job->wait_ms < PLACERULE_WAIT_MOST_MS ? job->wait_ms : PLACERULE_WAIT_MOST_MS;
    return (uint64_t)wait_ms + PLACERULE_AGING_MS;
}

static uint32_t work_ms(const placerule_job *job) {
    return job->guessed ? PLACERULE_GUESS_MS : job->processor_ms;
}

bool placerule_before(const placerule_job *left, const placerule_job *right) {
    uint64_t left_rank = work_ms(left) * aged_ms(right);
    uint64_t right_rank = work_ms(right) * aged_ms(left);
    return left_rank != right_rank ? left_rank < right_rank : left->number < right->number;
}
