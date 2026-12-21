#include "systems/desk/work/catalog/work_catalog.h"

_Static_assert(sizeof(work_step_mod) == WORK_STEP_MOD_BYTES, "work_step_mod is 1 byte");
_Static_assert(sizeof(work_playbook_mods_set) == WORK_PLAYBOOK_MODS_SET_BYTES, "playbook_mods_set is 40 bytes");
_Static_assert(offsetof(work_playbook_mods_set, step_count) == 32, "playbook_mods_set.step_count at 32");
_Static_assert(offsetof(work_playbook_mods_set, reserved) == 34, "playbook_mods_set.reserved at 34");

static const ev_field work_step_mod_fields[] = {
    {.name = "modifiers", .scalar = EV_U8, .offset = offsetof(work_step_mod, modifiers), .count = 1},
};

static const ev_field work_playbook_mods_set_fields[] = {
    {.name = "playbook_hash", .scalar = EV_U8, .offset = offsetof(work_playbook_mods_set, playbook_hash),
     .count = EV_BLOB_HASH_BYTES},
    {.name = "step_count", .scalar = EV_U16, .role = EV_TAIL_COUNT,
     .offset = offsetof(work_playbook_mods_set, step_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_STEPS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(work_playbook_mods_set, reserved), .count = 6},
};

const ev_entry work_playbook_mods_set_entry = {
    .name = "work.playbook_mods_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_playbook_mods_set), .fields = work_playbook_mods_set_fields,
    .field_count = sizeof work_playbook_mods_set_fields / sizeof work_playbook_mods_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_STEP_MODS_TAIL_MAX,
    .tail_record_bytes = sizeof(work_step_mod), .tail_fields = work_step_mod_fields,
    .tail_field_count = sizeof work_step_mod_fields / sizeof work_step_mod_fields[0],
};
