#ifndef LIB_MOD_STEPGUARD_TESTS_GUARDBENCH_REFUSER_H
#define LIB_MOD_STEPGUARD_TESTS_GUARDBENCH_REFUSER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    GUARDBENCH_MANY = EV_SCOPE_KINDS,
    GUARDBENCH_QUIET,
    GUARDBENCH_TICK,
    GUARDBENCH_WAKE,
    GUARDBENCH_ASK,
    GUARDBENCH_ASKS = 10
};

typedef enum { GUARDBENCH_FINE = 0, GUARDBENCH_UNDECLARED, GUARDBENCH_UNRESERVED } guardbench_act;

typedef struct guardbench_ask {
    uint64_t act;
} guardbench_ask;

extern const ev_entry guardbench_ask_entries[GUARDBENCH_ASKS];
extern const ev_module guardbench_refuser_module;

void guardbench_refuse_ticks(bool refuse);

#endif
