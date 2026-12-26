#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"

static bool same_key(const nodework_key *left, const nodework_key *right) {
    return left->seq == right->seq && left->cluster == right->cluster && left->epoch == right->epoch;
}

const nodebook_job *nodebook_find_job(const nodebook_state *state, uint64_t number) {
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodebook_job *job = &state->jobs[index];
        if (job->phase != NODEBOOK_JOB_FREE && job->number == number) return job;
    }
    return NULL;
}

const nodebook_try *nodebook_find_try(const nodebook_state *state, const nodework_key *key) {
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &state->tries[index];
        if (row->phase != NODEBOOK_FREE && same_key(&row->key, key)) return row;
    }
    return NULL;
}

const nodebook_try *nodebook_open_try(const nodebook_state *state, uint64_t job, const nodework_key *except) {
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &state->tries[index];
        if (!nodebook_try_open(row) || row->job != job) continue;
        if (except == NULL || !same_key(&row->key, except)) return row;
    }
    return NULL;
}

bool nodebook_find_seen(ev_bytes list, const nodework_key *key, nodework_seen *seen) {
    for (size_t offset = 0; list.len - offset >= sizeof *seen; offset += sizeof *seen) {
        memcpy(seen, list.bytes + offset, sizeof *seen);
        if (same_key(&seen->key, key)) return true;
    }
    return false;
}

bool nodebook_job_waits(const nodebook_state *state, const nodebook_job *job) {
    return job->phase == NODEBOOK_JOB_OPEN && nodebook_open_try(state, job->number, NULL) == NULL;
}

bool nodebook_has_job_room(const nodebook_state *state) {
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        if (state->jobs[index].phase == NODEBOOK_JOB_FREE) return true;
    }
    return false;
}

bool nodebook_takes_report(const nodebook_state *state, const nodework_report *report) {
    const nodebook_node *node;
    if (report->node >= NODEBOOK_NODES) return false;
    node = &state->nodes[report->node];
    if (report->starts != node->starts) return report->starts > node->starts;
    return report->number > node->number;
}

static bool job_takes_try(const nodebook_state *state, const nodework_placed *placed) {
    const nodebook_job *job = nodebook_find_job(state, placed->job);
    uint32_t open = 0;
    if (job == NULL || job->phase != NODEBOOK_JOB_OPEN) return false;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &state->tries[index];
        if (row->job != placed->job || !nodebook_try_open(row)) continue;
        if (row->node == placed->node) return false;
        open++;
    }
    return open < NODEBOOK_OPEN_MOST;
}

static bool has_try_room(const nodebook_state *state) {
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        if (state->tries[index].phase == NODEBOOK_FREE) return true;
    }
    return false;
}

bool nodebook_takes_placed(const nodebook_state *state, const nodework_placed *placed) {
    if (placed->epoch != NODEBOOK_EPOCH || placed->node >= NODEBOOK_NODES) return false;
    if (nodebook_places_used(state, placed->node) >= NODEWORK_TRIES_MOST) return false;
    return has_try_room(state) && job_takes_try(state, placed);
}

uint32_t nodebook_places_used(const nodebook_state *state, uint16_t node) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &state->tries[index];
        if (row->phase != NODEBOOK_FREE && row->node == node) used++;
    }
    return used;
}

static void add_demand(nodework_demand *sum, const nodework_demand *demand) {
    sum->memory_bytes += demand->memory_bytes;
    sum->disk_bytes += demand->disk_bytes;
    sum->network_bytes += demand->network_bytes;
    sum->cpu_milli += demand->cpu_milli;
    sum->disk_operations += demand->disk_operations;
}

nodework_demand nodebook_room_used(const nodebook_state *state, uint16_t node) {
    nodework_demand used = {0};
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &state->tries[index];
        const nodebook_job *job;
        if (row->node != node || !nodebook_try_open(row)) continue;
        job = nodebook_find_job(state, row->job);
        if (job != NULL) add_demand(&used, &job->demand);
    }
    return used;
}
