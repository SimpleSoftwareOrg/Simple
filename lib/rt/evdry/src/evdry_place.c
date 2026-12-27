#include <string.h>

#include "lib/rt/evdry/src/evdry_internal.h"

typedef struct place_move {
    const evplan *plan;
    unsigned char *base;
    uint16_t system;
    uint16_t count;
    uint32_t reserved;
} place_move;

bool evdry_place_holds(const ev_system *system, const ev_application *application, uint16_t system_index) {
    if (application == NULL) return system_index <= 1;
    if (application->systems == NULL || application->system_count > EV_MAX_SYSTEMS) return false;
    return system_index < application->system_count && application->systems[system_index] == system;
}

static bool add_states(const ev_instance *instances, uint16_t count, size_t *bytes) {
    for (uint16_t index = 0; index < count; index++) {
        if (instances[index].module == NULL) return false;
        if (!evdry_align8_add(*bytes, instances[index].module->state_bytes, bytes)) return false;
    }
    return true;
}

static bool system_states(const ev_system *system, size_t *bytes) {
    *bytes = 0;
    for (uint16_t part = 0; part < system->subsystem_count; part++) {
        if (!add_states(system->subsystems[part].instances, system->subsystems[part].instance_count, bytes)) return false;
    }
    return add_states(system->shared, system->shared_count, bytes);
}

bool evdry_place_need(const evdry_need_args *args, evdry_need_bytes *need) {
    evplan_counts counts;
    if (!evplan_need(args->application, &counts)) return false;
    need->kinds = counts.kinds;
    need->refs = counts.refs;
    need->instances = counts.instances;
    return system_states(args->system, &need->state_bytes);
}

static uintptr_t place_address(const void *pointer) {
    uintptr_t address = 0;
    memcpy(&address, &pointer, sizeof address);
    return address;
}

static const void *moved_read(const place_move *move, const void *state) {
    uintptr_t wanted = place_address(state);
    size_t offset = 0;
    for (uint16_t number = 0; number < move->count; number++) {
        const evplan_instance *owner = evplan_instance_at(move->plan, move->system, number);
        uintptr_t first = place_address(owner->state);
        uint32_t bytes = owner->module->state_bytes;
        if (owner->state != NULL && wanted >= first && wanted - first < bytes) return move->base + offset + (wanted - first);
        offset += evdry_align8_value(bytes);
    }
    return state;
}

static void move_reads(const place_move *move, evplan_instance *instance) {
    for (uint32_t read = 0; read < instance->view.read_count; read++) {
        instance->reads[read].state = moved_read(move, instance->reads[read].state);
    }
}

void evdry_place_states(const evdry *dry, const evplan *plan) {
    place_move move = {.plan = plan, .base = dry->twin.true_base, .system = dry->system_index,
                       .count = evplan_instance_count(plan, dry->system_index)};
    size_t offset = 0;
    for (uint16_t number = 0; number < move.count; number++) move_reads(&move, evplan_instance_at(plan, move.system, number));
    for (uint16_t number = 0; number < move.count; number++) {
        evplan_instance *instance = evplan_instance_at(plan, move.system, number);
        uint32_t bytes = instance->module->state_bytes;
        if (bytes == 0) continue;
        instance->state = move.base + offset;
        offset += evdry_align8_value(bytes);
    }
}
