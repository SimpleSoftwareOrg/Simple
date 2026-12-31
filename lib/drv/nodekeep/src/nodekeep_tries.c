#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/nodekeep/src/nodekeep_state.h"

attemptfile_key nodekeep_key(const nodework_key *key) {
    return (attemptfile_key){.seq = key->seq, .cluster = key->cluster, .epoch = key->epoch};
}

bool nodekeep_is_idle(const nodekeep_try *row) {
    return row->seen.phase == NODEWORK_ACCEPTED && row->box == NODEKEEP_BOX_GONE;
}

bool nodekeep_never_ran(const nodekeep_try *row) {
    return row->seen.phase == NODEKEEP_NOTHING || nodekeep_is_idle(row);
}

nodekeep_try *nodekeep_find(nodekeep *node, const attemptfile_key *key) {
    for (uint32_t index = 0; index < NODEKEEP_TRIES; index++) {
        nodekeep_try *row = &node->tries[index];
        if (row->seen.phase != NODEKEEP_NOTHING && row->seen.key.seq == key->seq) return row;
    }
    return NULL;
}

static nodekeep_try *new_row(nodekeep *node, const attemptfile_key *key) {
    uint32_t place = 0;
    while (place < NODEKEEP_TRIES && node->tries[place].seen.phase != NODEKEEP_NOTHING) place++;
    node->tries[place] = (nodekeep_try){.seen = {.key = {key->seq, key->cluster, key->epoch}}};
    return &node->tries[place];
}

void nodekeep_meet(nodekeep *node, const attemptfile_key *key) {
    if (nodekeep_find(node, key) == NULL) nodekeep_settle(node, new_row(node, key));
}

nodekeep_try *nodekeep_look(nodekeep *node, const attemptfile_key *key) {
    nodekeep_try *row = nodekeep_find(node, key);
    if (row == NULL) row = new_row(node, key);
    nodekeep_settle(node, row);
    return row;
}

static void show_spec(nodekeep_try *row, const attemptfile_spec *spec) {
    row->demand = (nodework_demand){.memory_bytes = spec->demand.memory_bytes,
                                    .disk_bytes = spec->demand.disk_bytes,
                                    .network_bytes = spec->demand.network_bytes,
                                    .cpu_milli = spec->demand.cpu_milli,
                                    .disk_operations = spec->demand.disk_operations};
    memcpy(row->seen.spec_digest, spec->spec_digest, sizeof row->seen.spec_digest);
}

static void show_end(nodekeep_try *row, const attemptfile_end *end) {
    static const uint8_t causes[] = {[ATTEMPTFILE_CAUSE_EXIT] = NODEWORK_CAUSE_EXIT,       [ATTEMPTFILE_CAUSE_WALL] = NODEWORK_CAUSE_WALL,
                                     [ATTEMPTFILE_CAUSE_STOPPED] = NODEWORK_CAUSE_STOPPED, [ATTEMPTFILE_CAUSE_MEMORY] = NODEWORK_CAUSE_MEMORY,
                                     [ATTEMPTFILE_CAUSE_DISK] = NODEWORK_CAUSE_DISK,       [ATTEMPTFILE_CAUSE_REBOOT] = NODEWORK_CAUSE_REBOOT,
                                     [ATTEMPTFILE_CAUSE_LOST] = NODEWORK_CAUSE_LOST};
    row->seen.cause = causes[end->cause % (sizeof causes / sizeof causes[0])];
    row->seen.code = end->code;
    row->seen.cpu_ms = end->cpu_ms;
    row->seen.peak_kib = end->peak_kib;
    memcpy(row->seen.result_digest, end->result_digest, sizeof row->seen.result_digest);
}

static bool judge_end(nodekeep *node, const nodekeep_try *row, nodekeep_found *found) {
    const bool rebooted = found->has_started && found->started.boot != node->setup.boot;
    found->end = (attemptfile_end){.key = nodekeep_key(&row->seen.key),
                                   .cause = row->stopping ? ATTEMPTFILE_CAUSE_STOPPED : ATTEMPTFILE_CAUSE_LOST};
    if (rebooted) found->end.cause = ATTEMPTFILE_CAUSE_REBOOT;
    return nodekeep_store_end(node, &found->end);
}

static uint8_t phase_of(const nodekeep_try *row, const nodekeep_found *found) {
    if (found->has_end) return NODEWORK_ENDED;
    if (row->box == NODEKEEP_BOX_GONE) return found->has_spec ? NODEWORK_ACCEPTED : NODEKEEP_NOTHING;
    return found->has_started || (row->box == NODEKEEP_BOX_ALIVE && !found->has_spec) ? NODEWORK_RUNNING : NODEWORK_ACCEPTED;
}

static bool has_vanished(const nodekeep_try *row, nodekeep_box box, const nodekeep_found *found) {
    const bool began = found->has_started || (row->box == NODEKEEP_BOX_ALIVE && !found->has_spec);
    return !found->has_end && box == NODEKEEP_BOX_GONE && began;
}

static void show(nodekeep *node, nodekeep_try *row, const nodekeep_found *found) {
    const uint8_t phase = phase_of(row, found);
    if (found->has_spec) show_spec(row, &found->spec);
    if (found->has_end) show_end(row, &found->end);
    if (phase != row->seen.phase && row != &node->tries[NODEKEEP_TRIES]) node->changed = true;
    row->seen.phase = phase;
}

void nodekeep_settle(nodekeep *node, nodekeep_try *row) {
    const attemptfile_key key = nodekeep_key(&row->seen.key);
    const nodekeep_box box = node->setup.boxes.ops->state(node->setup.boxes.context, &key);
    nodekeep_found found;
    nodekeep_read(node, &key, &found);
    if (!node->failed && has_vanished(row, box, &found)) found.has_end = judge_end(node, row, &found);
    if (node->failed) return;
    row->box = box;
    show(node, row, &found);
}

static bool fits(const nodework_demand *used, const nodework_demand *size) {
    return used->memory_bytes <= size->memory_bytes && used->disk_bytes <= size->disk_bytes &&
           used->network_bytes <= size->network_bytes && used->cpu_milli <= size->cpu_milli &&
           used->disk_operations <= size->disk_operations;
}

bool nodekeep_has_room(const nodekeep *node, const nodekeep_try *place, const nodework_demand *demand) {
    nodework_demand used = *demand;
    for (uint32_t index = 0; index < NODEKEEP_TRIES; index++) {
        const nodekeep_try *row = &node->tries[index];
        if (row->seen.phase == NODEKEEP_NOTHING || row->seen.phase == NODEWORK_ENDED) continue;
        used.memory_bytes += row->demand.memory_bytes;
        used.disk_bytes += row->demand.disk_bytes;
        used.network_bytes += row->demand.network_bytes;
        used.cpu_milli += row->demand.cpu_milli;
        used.disk_operations += row->demand.disk_operations;
    }
    return place != &node->tries[NODEKEEP_TRIES] && fits(&used, &node->setup.size);
}

void nodekeep_drop(nodekeep *node, nodekeep_try *row) {
    const attemptfile_key key = nodekeep_key(&row->seen.key);
    if (row->seen.phase == NODEKEEP_NOTHING || !node->setup.boxes.ops->forget(node->setup.boxes.context, &key)) return;
    nodekeep_remove(node, &key);
    if (node->failed) return;
    *row = (nodekeep_try){0};
    node->changed = true;
}
