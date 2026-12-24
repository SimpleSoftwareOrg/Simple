#ifndef LIB_MOD_STEPGUARD_CATALOG_STEPGUARD_CATALOG_H
#define LIB_MOD_STEPGUARD_CATALOG_STEPGUARD_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { STEPGUARD_MANY_BYTES = 24, STEPGUARD_QUIET_BYTES = 16 };

typedef struct stepguard_many {
    int64_t since_us;
    uint32_t count;
    uint16_t reason;
    uint16_t module;
    uint16_t kind;
    uint16_t emit_kind;
    uint32_t reserved;
} stepguard_many;

typedef struct stepguard_quiet {
    int64_t last_us;
    uint32_t count;
    uint32_t reserved;
} stepguard_quiet;

_Static_assert(sizeof(stepguard_many) == STEPGUARD_MANY_BYTES, "stepguard.many is 24 bytes");
_Static_assert(sizeof(stepguard_quiet) == STEPGUARD_QUIET_BYTES, "stepguard.quiet is 16 bytes");

extern const ev_entry stepguard_many_entry;
extern const ev_entry stepguard_quiet_entry;
extern const ev_catalog stepguard_library;

#endif
