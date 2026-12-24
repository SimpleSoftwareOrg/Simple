#include "lib/ds/levelrule/levelrule.h"

#include <stdbool.h>
#include <stdint.h>

static uint32_t given_level(const levelrule_job *job) {
    bool known = job->level >= LEVELRULE_NOW && job->level <= LEVELRULE_LATER;
    return known ? job->level : LEVELRULE_USUAL;
}

static uint32_t lifted_level(const levelrule_job *job) {
    uint32_t level = given_level(job);
    uint32_t lifts = job->wait_ms / LEVELRULE_LIFT_MS;
    if (level <= LEVELRULE_HIGH) return level;
    return lifts < level - LEVELRULE_HIGH ? level - lifts : LEVELRULE_HIGH;
}

static uint32_t queue_place(const levelrule_job *job) {
    return job->place != 0 ? job->place - 1u : UINT32_MAX;
}

static bool own_before(const levelrule_job *left, const levelrule_job *right, const levelrule_order *own) {
    bool forward = own->before(own->context, left->number, right->number);
    bool backward = own->before(own->context, right->number, left->number);
    return forward != backward ? forward : left->number < right->number;
}

bool levelrule_before(const levelrule_job *left, const levelrule_job *right, const levelrule_order *own) {
    uint32_t left_level = lifted_level(left);
    uint32_t right_level = lifted_level(right);
    uint32_t left_place = queue_place(left);
    uint32_t right_place = queue_place(right);
    if (left_level != right_level) return left_level < right_level;
    if (left_place != right_place) return left_place < right_place;
    return own_before(left, right, own);
}
