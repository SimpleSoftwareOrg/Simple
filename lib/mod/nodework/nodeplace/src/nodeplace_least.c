#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"
#include "lib/mod/nodework/nodeplace/src/nodeplace_internal.h"

enum { KIB = 1024, BEST = 0, OTHER = 1, PAIR = 2 };

static uint32_t kib_within(uint64_t bytes) {
    uint64_t kib = bytes / KIB;
    if (kib > DEMAND_LARGEST) return DEMAND_LARGEST;
    return kib & UINT32_MAX;
}

static uint32_t kib_around(uint64_t bytes) {
    uint64_t kib = bytes / KIB + (bytes % KIB != 0 ? 1u : 0u);
    if (kib > UINT32_MAX) return UINT32_MAX;
    return kib & UINT32_MAX;
}

static placerule_job job_of(const nodework_demand *demand) {
    return (placerule_job){.claim = {.processor_milli = demand->cpu_milli,
                                     .memory_kib = kib_around(demand->memory_bytes),
                                     .space_kib = kib_around(demand->disk_bytes),
                                     .disk_operations_per_s = demand->disk_operations,
                                     .network_kib_per_s = kib_around(demand->network_bytes)}};
}

static demand_claim size_of(const nodework_demand *size) {
    return (demand_claim){.processor_milli = size->cpu_milli,
                          .memory_kib = kib_within(size->memory_bytes),
                          .space_kib = kib_within(size->disk_bytes),
                          .disk_operations_per_s = size->disk_operations,
                          .network_kib_per_s = kib_within(size->network_bytes)};
}

static placerule_machine machine_of(const nodeplace_node *node) {
    demand_claim size = size_of(&node->size);
    demand_claim room = size_of(&node->room);
    demand_claim booked = {.processor_milli = size.processor_milli - room.processor_milli,
                           .memory_kib = size.memory_kib - room.memory_kib,
                           .space_kib = size.space_kib - room.space_kib,
                           .disk_operations_per_s = size.disk_operations_per_s - room.disk_operations_per_s,
                           .network_kib_per_s = size.network_kib_per_s - room.network_kib_per_s};
    return (placerule_machine){.size = size, .booked = booked, .speed_milli = node->speed_milli,
                               .open = node->open && nodeplace_has_size(&node->size)};
}

static placerule_job rank_of(const nodeplace_job *job, bool later) {
    return (placerule_job){.number = later ? 1u : 0u, .processor_ms = job->processor_ms, .wait_ms = job->waited_ms,
                           .guessed = job->processor_ms == UINT32_MAX};
}

bool nodeplace_least_before(const nodeplace_job *left, const nodeplace_job *right) {
    placerule_job one = rank_of(left, left->number > right->number);
    placerule_job other = rank_of(right, right->number > left->number);
    return placerule_before(&one, &other);
}

bool nodeplace_least_fits(const nodeplace_node *node, const nodework_demand *demand) {
    placerule_machine machine = machine_of(node);
    placerule_job job = job_of(demand);
    return placerule_fits(&machine, &job) == PLACERULE_FITS;
}

nodeplace_answer nodeplace_least_loaded(const nodeplace_question *question) {
    placerule_machine machines[PAIR] = {[BEST] = {.open = false}};
    placerule_question pair = {.machines = machines, .count = PAIR, .job = job_of(&question->demand)};
    nodeplace_answer answer = {.reason = NODEPLACE_NO_OPEN_NODE};
    for (uint16_t number = 0; number < question->node_count; number++) {
        placerule_answer better;
        machines[OTHER] = machine_of(&question->nodes[number]);
        better = placerule_least_loaded(&pair);
        if (better.machine == OTHER) {
            machines[BEST] = machines[OTHER];
            answer = (nodeplace_answer){.node = number, .reason = NODEPLACE_CHOSEN};
        }
        if (better.reason > PLACERULE_NOT_OPEN) answer.reason = NODEPLACE_NO_ROOM;
    }
    return answer;
}
