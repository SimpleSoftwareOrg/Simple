#ifndef LIB_MOD_STEPGUARD_STEPGUARD_H
#define LIB_MOD_STEPGUARD_STEPGUARD_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/stepguard/catalog/stepguard_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    STEPGUARD_LIMIT = 3,
    STEPGUARD_LIMIT_MAX = 7,
    STEPGUARD_WINDOW_S = 600,
    STEPGUARD_SLOT_S = 60,
    STEPGUARD_SLOTS = STEPGUARD_WINDOW_S / STEPGUARD_SLOT_S,
    STEPGUARD_KINDS = 8,
    STEPGUARD_LOOK_S = 60
};

typedef struct stepguard_rule {
    uint32_t limit;
    uint32_t reserved;
} stepguard_rule;

typedef struct stepguard_slot {
    int64_t first_us;
    uint32_t count;
    uint32_t left_s;
    uint32_t by_row[STEPGUARD_KINDS];
} stepguard_slot;

typedef struct stepguard_row {
    uint32_t total;
    uint32_t borrowed;
    uint16_t kind;
    uint16_t reason;
    uint16_t module;
    uint16_t emit_kind;
} stepguard_row;

typedef struct stepguard_counts {
    int64_t last_us;
    uint32_t wake_s;
    uint32_t calm_s;
    uint32_t episode;
    uint32_t told;
    stepguard_slot fresh;
    stepguard_slot slots[STEPGUARD_SLOTS];
    stepguard_row rows[STEPGUARD_KINDS];
} stepguard_counts;

typedef struct stepguard_state {
    stepguard_rule rule;
    stepguard_counts counts;
} stepguard_state;

_Static_assert(sizeof(stepguard_rule) == 8, "stepguard_rule is 8 bytes");
_Static_assert(sizeof(stepguard_slot) == 48, "stepguard_slot is 48 bytes");
_Static_assert(sizeof(stepguard_row) == 16, "stepguard_row is 16 bytes");
_Static_assert(sizeof(stepguard_counts) == 680, "stepguard_counts is 680 bytes without padding");
_Static_assert(sizeof(stepguard_state) == 688, "stepguard_state is 688 bytes");

extern const ev_module stepguard_module;

#endif
