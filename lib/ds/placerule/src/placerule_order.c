#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"

static uint64_t aged_ms(const placerule_job *job) {
    uint32_t wait_ms = job->wait_ms < PLACERULE_WAIT_MOST_MS ? job->wait_ms : PLACERULE_WAIT_MOST_MS;
    return (uint64_t)wait_ms + PLACERULE_AGING_MS;
}

bool placerule_before(const placerule_job *left, const placerule_job *right) {
    uint64_t left_rank = left->processor_ms * aged_ms(right);
    uint64_t right_rank = right->processor_ms * aged_ms(left);
    return left_rank != right_rank ? left_rank < right_rank : left->number < right->number;
}
