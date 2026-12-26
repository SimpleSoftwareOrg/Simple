#ifndef TOOLS_CREW_EXAMPLES_02_LAMP_CATALOG_H
#define TOOLS_CREW_EXAMPLES_02_LAMP_CATALOG_H

#include <stddef.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    LAMP_TURNED = EV_SCOPE_KINDS,
    LAMP_ASKED,
    LAMP_TOLD,
    LAMP_QUIET,
    LAMP_CLOCK_TICK,
    LAMP_CLOCK_WAKE
};

enum { LAMP_UNKNOWN = 0, LAMP_OFF = 1, LAMP_ON = 2, LAMP_COUNT = 8 };

typedef struct lamp_turned {
    uint32_t lamp;
    uint32_t state;
} lamp_turned;

typedef struct lamp_asked {
    uint64_t ticket;
    uint64_t lamp;
} lamp_asked;

typedef struct lamp_told {
    uint64_t ticket;
    uint64_t lamp;
    uint64_t state;
} lamp_told;

typedef struct lamp_quiet {
    uint64_t after_s;
} lamp_quiet;

typedef struct lamp_lights {
    uint32_t state[LAMP_COUNT];
    uint64_t turns;
} lamp_lights;

_Static_assert(sizeof(lamp_turned) == 8 && sizeof(lamp_asked) == 16, "the layouts are fixed");
_Static_assert(sizeof(lamp_told) == 24 && sizeof(lamp_quiet) == 8, "the layouts are fixed");

extern const ev_entry lamp_turned_entry;
extern const ev_entry lamp_asked_entry;
extern const ev_entry lamp_told_entry;
extern const ev_entry lamp_quiet_entry;
extern const ev_catalog lamp_catalog;

#endif
