#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/farmmake/src/farmmake_internal.h"

enum {
    SIZES = 8,
    SPEEDS = 16,
    REFERENCE_SIZE = 3,
    REFERENCE_SPEED = 1000,
    MEMORY_KIB = 4194304,
    LITTLE_MEMORY_KIB = 1048576,
    DISK_OPERATIONS = 100000,
    SLOW_DISK_OPERATIONS = 300,
    HELD_S = 600
};

typedef struct machine_size {
    uint32_t cores;
    uint32_t space_kib;
    uint32_t network_kib;
} machine_size;

typedef struct machine_state {
    simrng_t random;
    uint32_t little;
    uint32_t slow;
} machine_state;

static const machine_size sizes[SIZES] = {{4, 500000000, 125000},    {8, 500000000, 125000},    {12, 1000000000, 1250000}, {16, 1000000000, 1250000},
                                          {24, 1000000000, 1250000}, {32, 2000000000, 1250000}, {48, 2000000000, 1250000}, {64, 2000000000, 1250000}};

static void draw_poor_ones(machine_state *state, uint32_t index) {
    state->little = index + 1u + farmmake_below(&state->random, 4);
    state->slow = index + 1u + farmmake_below(&state->random, 4);
}

static bool write_machine(farmmake *work, machine_state *state, uint32_t index) {
    uint32_t drawn = farmmake_below(&state->random, SIZES);
    uint32_t speed = 500u + 100u * farmmake_below(&state->random, SPEEDS);
    const machine_size *size = &sizes[index == 0 ? REFERENCE_SIZE : drawn];
    core_buf_t line = farmmake_new_line(work);
    if (index % 5u == 0) draw_poor_ones(state, index);
    farmmake_put_name(&line, 'm', index + 1u);
    farmmake_put_figures(&line,
                         (const uint32_t[]){size->cores * 1000u, index == 0 ? REFERENCE_SPEED : speed,
                                            size->cores * (index == state->little ? LITTLE_MEMORY_KIB : MEMORY_KIB), size->space_kib,
                                            index == state->slow ? SLOW_DISK_OPERATIONS : DISK_OPERATIONS, size->network_kib, HELD_S},
                         7);
    return farmmake_send(work, &line);
}

bool farmmake_write_machines(farmmake *work, const farmmake_request *request) {
    machine_state state = {.random = farmmake_stream(request->seed, FARMMAKE_DRAW_MACHINES)};
    core_buf_t line = farmmake_new_line(work);
    farmmake_put(&line, "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s");
    if (!farmmake_send(work, &line)) return false;
    for (uint32_t index = 0; index < request->machines; index++) {
        if (!write_machine(work, &state, index)) return false;
    }
    return true;
}
