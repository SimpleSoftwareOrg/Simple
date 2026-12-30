#include <stdint.h>

#include "lib/sim/machinesim/machinesim.h"

enum { PERMILLE = 1000, PART_LEAST = 750, PART_SPAN = 501 };

const machinesim_profile machinesim_profiles[MACHINESIM_PROFILES] = {
    {.name = "small", .cores_milli = 6000u, .speed_permille = 800u, .memory_bytes = 24000000000u,
     .disk_bytes = 400000000000u, .disk_ops = 20000u, .network_bytes = 100000000u},
    {.name = "wide", .cores_milli = 48000u, .speed_permille = 700u, .memory_bytes = 192000000000u,
     .disk_bytes = 3000000000000u, .disk_ops = 90000u, .network_bytes = 1000000000u},
    {.name = "quick", .cores_milli = 12000u, .speed_permille = 1500u, .memory_bytes = 48000000000u,
     .disk_bytes = 1500000000000u, .disk_ops = 300000u, .network_bytes = 250000000u},
};

static uint64_t vary(uint64_t figure, simrng_t *random) {
    const uint64_t part = PART_LEAST + simrng_u64(random) % PART_SPAN;
    const uint64_t varied = figure / PERMILLE * part + figure % PERMILLE * part / PERMILLE;
    return varied == 0 ? 1u : varied;
}

machinesim_profile machinesim_vary(const machinesim_profile *shape, simrng_t *random) {
    machinesim_profile varied = *shape;
    varied.cores_milli = vary(shape->cores_milli, random);
    varied.speed_permille = vary(shape->speed_permille, random);
    varied.memory_bytes = vary(shape->memory_bytes, random);
    varied.disk_bytes = vary(shape->disk_bytes, random);
    varied.disk_ops = vary(shape->disk_ops, random);
    varied.network_bytes = vary(shape->network_bytes, random);
    return varied;
}
