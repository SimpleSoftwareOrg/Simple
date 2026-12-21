#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_KEYS_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_KEYS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_KEYS_SCOPE = 2,
    WORK_PLAYBOOK_MODS_SET = WORK_KEYS_SCOPE * EV_SCOPE_KINDS + 72
};

enum {
    WORK_STEP_MOD_BYTES = 1,
    WORK_STEP_MODS_TAIL_MAX = 64,
    WORK_PLAYBOOK_MODS_SET_BYTES = 40,
    WORK_STEP_MOD_MASK = 15
};

typedef struct work_step_mod {
    uint8_t modifiers;
} work_step_mod;

typedef struct work_playbook_mods_set {
    uint8_t playbook_hash[EV_BLOB_HASH_BYTES];
    uint16_t step_count;
    uint8_t reserved[6];
} work_playbook_mods_set;

extern const ev_entry work_playbook_mods_set_entry;

#endif
