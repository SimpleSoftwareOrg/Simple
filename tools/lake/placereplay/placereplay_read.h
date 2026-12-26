#ifndef TOOLS_LAKE_PLACEREPLAY_PLACEREPLAY_READ_H
#define TOOLS_LAKE_PLACEREPLAY_PLACEREPLAY_READ_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/costbook/costbook.h"
#include "lib/ds/demand/demand.h"

enum { PLACEREPLAY_MACHINES = 24, PLACEREPLAY_CLASSES = 64, PLACEREPLAY_JOBS = 65536, PLACEREPLAY_NAME_BYTES = 32 };

static const uint64_t PLACEREPLAY_LATEST_MS = 281474976710655u;

typedef struct placereplay_machine {
    core_str_t name;
    demand_claim size;
    uint32_t speed_milli;
    uint32_t held_s;
} placereplay_machine;

typedef struct placereplay_machines {
    uint32_t count;
    placereplay_machine rows[PLACEREPLAY_MACHINES];
} placereplay_machines;

typedef struct placereplay_class {
    core_str_t name;
    demand first;
} placereplay_class;

typedef struct placereplay_classes {
    uint32_t count;
    placereplay_class rows[PLACEREPLAY_CLASSES];
} placereplay_classes;

typedef enum { PLACEREPLAY_EXIT = 0, PLACEREPLAY_WALL, PLACEREPLAY_MEMORY, PLACEREPLAY_DISK, PLACEREPLAY_ENDS } placereplay_end;

typedef struct placereplay_job {
    uint64_t asked_ms;
    uint64_t kind;
    uint32_t job_class;
    uint32_t machine;
    placereplay_end end;
    demand used;
} placereplay_job;

typedef struct placereplay_jobs {
    uint32_t count;
    uint32_t known[COSTBOOK_FIGURES];
    placereplay_job rows[PLACEREPLAY_JOBS];
} placereplay_jobs;

typedef struct placereplay_places {
    const placereplay_machines *machines;
    const placereplay_classes *classes;
} placereplay_places;

uint32_t placereplay_read_machines(core_str_t text, placereplay_machines *machines);
uint32_t placereplay_read_classes(core_str_t text, placereplay_classes *classes);
uint32_t placereplay_read_jobs(core_str_t text, const placereplay_places *places, placereplay_jobs *jobs);

#endif
