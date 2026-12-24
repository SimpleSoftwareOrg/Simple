#include "lib/ds/roomrule/tests/roomrule_kit.h"

enum { MEMORY = 0, SPACE, PROCESSOR, DISK, NETWORK, DIMENSIONS };

demand_claim roomrule_same_claim(uint32_t figure) {
    return (demand_claim){figure, figure, figure, figure, figure, 0};
}

roomrule_machine roomrule_plain_machine(void) {
    return (roomrule_machine){
        .size = roomrule_same_claim(1000),
        .limits = {.ceiling_memory_kib = 1000, .ceiling_space_kib = 1000, .writers = ROOMRULE_WRITERS},
    };
}

static int64_t figure_of(const demand_claim *claim, uint32_t dimension) {
    if (dimension == MEMORY) return claim->memory_kib;
    if (dimension == SPACE) return claim->space_kib;
    if (dimension == PROCESSOR) return claim->processor_milli;
    return dimension == DISK ? claim->disk_operations_per_s : claim->network_kib_per_s;
}

static bool complete(const demand_claim *claim) {
    for (uint32_t index = 0; index < DIMENSIONS; index++) {
        if (figure_of(claim, index) == DEMAND_UNKNOWN) return false;
    }
    return claim->unknown == 0;
}

static bool complete_machine(const roomrule_machine *machine) {
    const roomrule_limits *limits = &machine->limits;
    uint32_t single[] = {limits->ceiling_memory_kib, limits->ceiling_space_kib, limits->reserve_memory_kib, limits->reserve_space_kib,
                         limits->writers, machine->memory_wait_milli, machine->disk_wait_milli};
    bool whole = complete(&machine->size) && complete(&machine->others);
    for (uint32_t index = 0; index < sizeof single / sizeof single[0]; index++) whole = whole && single[index] != DEMAND_UNKNOWN;
    for (uint32_t index = 0; index < machine->count; index++) {
        const roomrule_job *job = &machine->jobs[index];
        whole = whole && complete(&job->booked) && (job->age_ms < 10001 || complete(&job->used));
    }
    return whole;
}

static int64_t jobs_take(const roomrule_machine *machine, uint32_t dimension) {
    int64_t sum = 0;
    for (uint32_t index = 0; index < machine->count; index++) {
        int64_t booked = figure_of(&machine->jobs[index].booked, dimension);
        int64_t used = figure_of(&machine->jobs[index].used, dimension);
        sum += used == DEMAND_UNKNOWN || used < booked ? booked : used;
    }
    return sum;
}

static int64_t plain_room(const roomrule_machine *machine, uint32_t dimension) {
    const roomrule_limits *limits = &machine->limits;
    int64_t room = figure_of(&machine->size, dimension) - figure_of(&machine->others, dimension);
    if (dimension == MEMORY) room -= limits->reserve_memory_kib;
    if (dimension == SPACE) room -= limits->reserve_space_kib;
    if (dimension == MEMORY && room > limits->ceiling_memory_kib) room = limits->ceiling_memory_kib;
    if (dimension == SPACE && room > limits->ceiling_space_kib) room = limits->ceiling_space_kib;
    room -= jobs_take(machine, dimension);
    return room > 0 ? room : 0;
}

static uint32_t plain_writers(const roomrule_machine *machine, bool closed) {
    uint32_t free_places = machine->limits.writers;
    for (uint32_t index = 0; index < machine->count; index++) {
        if (machine->jobs[index].written_kib >= 1048577 && free_places > 0) free_places--;
    }
    return closed ? 0 : free_places;
}

static bool nothing_given(const roomrule_answer *answer) {
    bool nothing = answer->closed == ROOMRULE_UNKNOWN && answer->writers == 0 && answer->only_small;
    for (uint32_t index = 0; index < DIMENSIONS; index++) nothing = nothing && figure_of(&answer->room, index) == 0;
    return nothing;
}

bool roomrule_plain_agrees(const roomrule_machine *machine, bool closed, const roomrule_answer *answer) {
    static const roomrule_reason words[] = {ROOMRULE_MEMORY, ROOMRULE_SPACE, ROOMRULE_PROCESSOR, ROOMRULE_DISK, ROOMRULE_NETWORK};
    roomrule_reason word = ROOMRULE_OPEN;
    if (answer->brake.closed != closed || answer->room.unknown != 0) return false;
    if (!complete_machine(machine)) return nothing_given(answer);
    for (uint32_t index = 0; index < DIMENSIONS; index++) {
        int64_t room = plain_room(machine, index);
        if (figure_of(&answer->room, index) != room) return false;
        if (room == 0 && word == ROOMRULE_OPEN) word = words[index];
    }
    return answer->closed == word && answer->only_small == (machine->memory_wait_milli > 100) && answer->writers == plain_writers(machine, closed);
}

roomrule_reason roomrule_plain_lets(const roomrule_machine *machine, bool closed, const roomrule_start *start) {
    bool heavy = start->written_kib >= 1048577;
    roomrule_reason word = ROOMRULE_OPEN;
    if (heavy && plain_writers(machine, false) == 0) word = ROOMRULE_WRITERS_FULL;
    if (heavy && closed) word = ROOMRULE_DISK_PRESSURE;
    if (machine->memory_wait_milli > 100 && start->memory_kib > 262143) word = ROOMRULE_MEMORY_PRESSURE;
    return complete_machine(machine) ? word : ROOMRULE_UNKNOWN;
}

bool roomrule_plain_closed(const roomrule_sample *samples, uint32_t count) {
    uint64_t run_end_ms = 0;
    bool running = false;
    for (uint32_t back = 1; back <= count; back++) {
        const roomrule_sample *sample = &samples[count - back];
        bool low = sample->disk_wait_milli < 100;
        if (!low && sample->disk_wait_milli > 200 && sample->disk_wait_milli != DEMAND_UNKNOWN) return true;
        if (low && !running) run_end_ms = sample->at_ms;
        if (low && run_end_ms - sample->at_ms >= 30000) return false;
        running = low;
    }
    return false;
}

bool roomrule_plain_limits_hold(const roomrule_machine *machine) {
    const roomrule_limits *limits = &machine->limits;
    uint64_t memory = 0;
    uint64_t space = 0;
    for (uint32_t index = 0; index < machine->count; index++) {
        memory += machine->jobs[index].booked.memory_kib;
        space += machine->jobs[index].booked.space_kib;
    }
    if (memory > limits->ceiling_memory_kib || memory + limits->reserve_memory_kib > machine->size.memory_kib) return false;
    return space <= limits->ceiling_space_kib && space + limits->reserve_space_kib <= machine->size.space_kib;
}
