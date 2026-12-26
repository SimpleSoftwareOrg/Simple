#include "tools/lake/names/tests/lakenames_made.h"

static const ev_field till_wide_fields[] = {
    {.name = "huge", .scalar = EV_U64, .offset = 0, .count = 1},
    {.name = "deep", .scalar = EV_I64, .offset = 8, .count = 1},
    {.name = "large", .scalar = EV_U32, .offset = 16, .count = 1},
    {.name = "cold", .scalar = EV_I32, .offset = 20, .count = 1},
    {.name = "middle", .scalar = EV_U16, .offset = 24, .count = 1},
    {.name = "below", .scalar = EV_I16, .offset = 26, .count = 1},
    {.name = "tiny", .scalar = EV_U8, .offset = 28, .count = 1},
    {.name = "minus", .scalar = EV_I8, .offset = 29, .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 30, .count = 2},
};

static const ev_entry till_wide = {
    .name = "till.wide", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = 32,
    .fields = till_wide_fields, .field_count = sizeof till_wide_fields / sizeof till_wide_fields[0],
};

static const ev_field till_lists_fields[] = {
    {.name = "marks", .scalar = EV_U16, .offset = 0, .count = 3},
    {.name = "pair", .scalar = EV_U8, .offset = 6, .count = 2},
    {.name = "levels", .scalar = EV_I32, .offset = 8, .count = 2},
    {.name = "digest", .scalar = EV_U8, .offset = 16, .count = 4},
    {.name = "word", .scalar = EV_CHAR, .offset = 20, .count = 8},
};

static const ev_entry till_lists = {
    .name = "till.lists", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = 28,
    .fields = till_lists_fields, .field_count = sizeof till_lists_fields / sizeof till_lists_fields[0],
};

static const ev_field till_note_fields[] = {
    {.name = "amount", .scalar = EV_I64, .offset = 0, .count = 1},
    {.name = "first_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 8, .count = 1},
    {.name = "second_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = 10, .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 11, .count = 1},
    {.name = "who.number", .scalar = EV_U32, .offset = 12, .count = 1},
};

static const ev_entry till_note = {
    .name = "till.note", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 16,
    .fields = till_note_fields, .field_count = sizeof till_note_fields / sizeof till_note_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = 64,
};

static const ev_field till_batch_fields[] = {
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = 0, .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 1, .count = 7},
};

static const ev_field till_batch_records[] = {
    {.name = "figure", .scalar = EV_I64, .offset = 0, .count = 1},
    {.name = "code", .scalar = EV_U16, .offset = 8, .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 10, .count = 6},
};

static const ev_entry till_batch = {
    .name = "till.batch", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8,
    .fields = till_batch_fields, .field_count = sizeof till_batch_fields / sizeof till_batch_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = 64,
    .tail_record_bytes = 16, .tail_fields = till_batch_records, .tail_field_count = sizeof till_batch_records / sizeof till_batch_records[0],
};

static const ev_field hinge_opened_fields[] = {
    {.name = "times", .scalar = EV_U64, .offset = 0, .count = 1},
};

static const ev_entry hinge_opened = {
    .name = "hinge.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8,
    .fields = hinge_opened_fields, .field_count = sizeof hinge_opened_fields / sizeof hinge_opened_fields[0],
};

static const ev_entry *const till_entries[] = {&till_wide, &till_lists, &till_note, &till_batch};
static const ev_entry *const hinge_entries[] = {&hinge_opened};

const ev_catalog lakenames_made_till = {.name = "shop.till", .scope = 1, .entries = till_entries, .entry_count = 4};
const ev_catalog lakenames_made_foreign = {.name = "shop.foreign", .scope = EV_SCOPE_FOREIGN, .entries = hinge_entries, .entry_count = 1};
const ev_catalog lakenames_made_hinge = {.name = "door.hinge", .scope = 1, .entries = hinge_entries, .entry_count = 1};

static const ev_subsystem shop_subsystems[] = {{.name = "till", .catalog = &lakenames_made_till}};
static const ev_subsystem door_subsystems[] = {{.name = "hinge", .catalog = &lakenames_made_hinge}};

static const ev_system shop_system = {
    .name = "shop", .subsystems = shop_subsystems, .subsystem_count = 1, .foreign = &lakenames_made_foreign,
};
static const ev_system door_system = {.name = "door", .subsystems = door_subsystems, .subsystem_count = 1};
static const ev_system *const made_systems[] = {&shop_system, &door_system};

const ev_application lakenames_made = {.name = "made", .systems = made_systems, .system_count = 2};

const lakenames_place lakenames_made_places[LAKENAMES_MADE_PLACES] = {
    {&ev_rt_catalog, "lib/rt/evdecl"},
    {&lakenames_made_till, "systems/shop/till/catalog"},
    {&lakenames_made_foreign, "systems/shop/foreign"},
    {&lakenames_made_hinge, "systems/door/hinge/catalog"},
};
