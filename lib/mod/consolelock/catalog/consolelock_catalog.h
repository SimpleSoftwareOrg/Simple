#ifndef LIB_MOD_CONSOLELOCK_CATALOG_CONSOLELOCK_CATALOG_H
#define LIB_MOD_CONSOLELOCK_CATALOG_CONSOLELOCK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CONSOLELOCK_PROBE_BYTES = 8,
    CONSOLELOCK_LOCKED_BYTES = 16,
    CONSOLELOCK_UNLOCKED_BYTES = 8
};

enum {
    CONSOLELOCK_REASON_HELD = 1,
    CONSOLELOCK_REASON_PERM = 2,
    CONSOLELOCK_REASON_SYMLINK = 3,
    CONSOLELOCK_REASON_NOT_REGULAR = 4,
    CONSOLELOCK_REASON_WRONG_OWNER = 5,
    CONSOLELOCK_REASON_IO = 6
};

typedef struct consolelock_probe {
    uint64_t probe_num;
} consolelock_probe;

typedef struct consolelock_locked {
    uint64_t probe_num;
    uint8_t reason;
    uint8_t reserved[7];
} consolelock_locked;

typedef struct consolelock_unlocked {
    uint64_t probe_num;
} consolelock_unlocked;

_Static_assert(sizeof(consolelock_probe) == CONSOLELOCK_PROBE_BYTES, "probe is 8 bytes");
_Static_assert(sizeof(consolelock_locked) == CONSOLELOCK_LOCKED_BYTES, "locked is 16 bytes");
_Static_assert(offsetof(consolelock_locked, reason) == 8, "locked.reason at 8");
_Static_assert(offsetof(consolelock_locked, reserved) == 9, "locked.reserved at 9");
_Static_assert(sizeof(consolelock_unlocked) == CONSOLELOCK_UNLOCKED_BYTES, "unlocked is 8 bytes");

extern const ev_entry consolelock_probe_entry;
extern const ev_entry consolelock_locked_entry;
extern const ev_entry consolelock_unlocked_entry;
extern const ev_catalog consolelock_library;

#endif
