#ifndef LIB_MOD_STEPGUARD_CATALOG_STEPGUARD_CATALOG_H
#define LIB_MOD_STEPGUARD_CATALOG_STEPGUARD_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { STEPGUARD_MANY_BYTES = 32, STEPGUARD_QUIET_BYTES = 16, STEPGUARD_SYSTEM_MOST = 16 };

typedef struct stepguard_many {
    int64_t since_us;
    uint32_t count;
    uint16_t reason;
    uint16_t module;
    uint16_t kind;
    uint16_t emit_kind;
    uint32_t of_kind;
    uint16_t system;
    uint16_t spare_code;
    uint32_t spare;
} stepguard_many;

typedef struct stepguard_quiet {
    int64_t last_us;
    uint32_t count;
    uint16_t system;
    uint16_t spare_code;
} stepguard_quiet;

_Static_assert(sizeof(stepguard_many) == STEPGUARD_MANY_BYTES, "stepguard.many is 32 bytes");
_Static_assert(sizeof(stepguard_quiet) == STEPGUARD_QUIET_BYTES, "stepguard.quiet is 16 bytes");
_Static_assert(offsetof(stepguard_many, emit_kind) == 18, "stepguard.many.emit_kind is at 18");
_Static_assert(offsetof(stepguard_many, of_kind) == 20, "stepguard.many.of_kind is at 20");
_Static_assert(offsetof(stepguard_many, system) == 24, "stepguard.many.system is at 24");
_Static_assert(offsetof(stepguard_many, spare_code) == 26, "stepguard.many.spare_code is at 26");
_Static_assert(offsetof(stepguard_many, spare) == 28, "stepguard.many.spare is at 28");
_Static_assert(offsetof(stepguard_quiet, system) == 12, "stepguard.quiet.system is at 12");
_Static_assert(offsetof(stepguard_quiet, spare_code) == 14, "stepguard.quiet.spare_code is at 14");

extern const ev_entry stepguard_many_entry;
extern const ev_entry stepguard_quiet_entry;
extern const ev_catalog stepguard_library;

#endif
