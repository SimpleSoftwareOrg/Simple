#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/farmmake/src/farmmake_internal.h"

typedef struct figure_range {
    uint32_t least;
    uint32_t most;
} figure_range;

static const figure_range short_ranges[FARMMAKE_DRAWN] = {{2000, 60000}, {1, 4}, {131072, 2097152}, {1024, 1048576}, {1024, 1048576}, {64, 262144}};
static const figure_range long_ranges[FARMMAKE_DRAWN] = {{300000, 2400000},   {2, 8},          {1048576, 8388608}, {1048576, 16777216},
                                                         {1048576, 16777216}, {1024, 1048576}};

static void draw_kind(simrng_t *random, const figure_range *ranges, farmmake_kind *kind) {
    for (uint32_t figure = 0; figure < FARMMAKE_DRAWN; figure++) {
        kind->figures[figure] = ranges[figure].least + farmmake_below(random, ranges[figure].most - ranges[figure].least + 1u);
    }
}

void farmmake_draw_kinds(farmmake *work, const farmmake_request *request) {
    simrng_t random = farmmake_stream(request->seed, FARMMAKE_DRAW_KINDS);
    for (uint32_t index = 0; index < request->classes * FARMMAKE_KINDS; index++) {
        uint32_t kind = index % FARMMAKE_KINDS;
        draw_kind(&random, kind + 1u == FARMMAKE_KINDS ? long_ranges : short_ranges, &work->kinds[index / FARMMAKE_KINDS][kind]);
    }
}

static uint32_t safe_value(const farmmake_kind *kinds, farmmake_figure figure) {
    uint32_t largest = 0;
    for (uint32_t kind = 0; kind < FARMMAKE_KINDS; kind++) {
        if (kinds[kind].figures[figure] > largest) largest = kinds[kind].figures[figure];
    }
    return 2u * largest;
}

static bool write_class(farmmake *work, uint32_t index) {
    const farmmake_kind *kinds = work->kinds[index];
    const uint32_t *first = kinds[0].figures;
    core_buf_t line = farmmake_new_line(work);
    farmmake_put_name(&line, 'c', index + 1u);
    farmmake_put_figures(&line,
                         (const uint32_t[]){first[FARMMAKE_RUN], first[FARMMAKE_RUN] * first[FARMMAKE_THREADS], first[FARMMAKE_MEMORY],
                                            first[FARMMAKE_SPACE], first[FARMMAKE_DISK] / 32u + 1u, first[FARMMAKE_DISK], first[FARMMAKE_NETWORK],
                                            safe_value(kinds, FARMMAKE_MEMORY), safe_value(kinds, FARMMAKE_SPACE)},
                         9);
    return farmmake_send(work, &line);
}

bool farmmake_write_classes(farmmake *work, const farmmake_request *request) {
    core_buf_t line = farmmake_new_line(work);
    farmmake_put(&line,
                 "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib");
    if (!farmmake_send(work, &line)) return false;
    farmmake_draw_kinds(work, request);
    for (uint32_t index = 0; index < request->classes; index++) {
        if (!write_class(work, index)) return false;
    }
    return true;
}
