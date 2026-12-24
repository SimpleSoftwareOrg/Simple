#include <stdint.h>

#include "lib/sim/machinesim/machinesim.h"

#define GIGABYTE 1000000000ull
#define MEGABYTE 1000000ull

enum { PERMILLE = 1000, PART_LEAST = 750, PART_SPAN = 501 };

const machinesim_profile machinesim_profiles[MACHINESIM_PROFILES] = {
    {"small", 6000u, 800u, 24u * GIGABYTE, 400u * GIGABYTE, 20000u, 100u * MEGABYTE},
    {"wide", 48000u, 700u, 192u * GIGABYTE, 3000u * GIGABYTE, 90000u, 1000u * MEGABYTE},
    {"quick", 12000u, 1500u, 48u * GIGABYTE, 1500u * GIGABYTE, 300000u, 250u * MEGABYTE},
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
