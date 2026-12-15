#include "systems/trade/recipes/catalog/recipes_catalog.h"

static const ev_field recipes_recipe_set_fields[] = {
    {.name = "product", .scalar = EV_U32, .offset = offsetof(recipes_recipe_set, product), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(recipes_recipe_set, count), .count = 1,
     .bounded = true, .low = 0, .high = RECIPES_PARTS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(recipes_recipe_set, reserved), .count = 3},
};

static const ev_field recipes_part_fields[] = {
    {.name = "stock", .scalar = EV_U32, .offset = offsetof(recipes_part, stock), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "amount_milli", .scalar = EV_I32, .offset = offsetof(recipes_part, amount_milli), .count = 1,
     .bounded = true, .low = 1, .high = RECIPES_AMOUNT_MILLI_MAX},
};

static const ev_field recipes_recipe_dropped_fields[] = {
    {.name = "product", .scalar = EV_U32, .offset = offsetof(recipes_recipe_dropped, product), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field recipes_size_set_fields[] = {
    {.name = "stock", .scalar = EV_U32, .offset = offsetof(recipes_size_set, stock), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "unit", .scalar = EV_U8, .offset = offsetof(recipes_size_set, unit), .count = 1,
     .bounded = true, .low = RECIPES_UNIT_ML, .high = RECIPES_UNIT_PIECE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(recipes_size_set, reserved), .count = 3},
    {.name = "size_milli", .scalar = EV_I32, .offset = offsetof(recipes_size_set, size_milli), .count = 1,
     .bounded = true, .low = 1, .high = RECIPES_SIZE_MILLI_MAX},
};

const ev_entry recipes_recipe_set_entry = {
    .name = "recipes.recipe_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(recipes_recipe_set),
    .fields = recipes_recipe_set_fields,
    .field_count = sizeof recipes_recipe_set_fields / sizeof recipes_recipe_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = RECIPES_PARTS_MAX * sizeof(recipes_part),
    .tail_record_bytes = sizeof(recipes_part), .tail_fields = recipes_part_fields,
    .tail_field_count = sizeof recipes_part_fields / sizeof recipes_part_fields[0]};

const ev_entry recipes_recipe_dropped_entry = {
    .name = "recipes.recipe_dropped", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(recipes_recipe_dropped),
    .fields = recipes_recipe_dropped_fields,
    .field_count = sizeof recipes_recipe_dropped_fields / sizeof recipes_recipe_dropped_fields[0]};

const ev_entry recipes_size_set_entry = {
    .name = "recipes.size_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(recipes_size_set),
    .fields = recipes_size_set_fields,
    .field_count = sizeof recipes_size_set_fields / sizeof recipes_size_set_fields[0]};

static const ev_field recipes_night_drained_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(recipes_night_drained, night), .count = 1,
     .bounded = true, .low = RECIPES_NIGHT_MIN, .high = RECIPES_NIGHT_MAX},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(recipes_night_drained, count), .count = 1,
     .bounded = true, .low = 0, .high = RECIPES_DRAINED_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(recipes_night_drained, flags), .count = 1,
     .bounded = true, .low = 0, .high = RECIPES_DRAINED_PARTIAL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(recipes_night_drained, reserved), .count = 1},
    {.name = "gen", .scalar = EV_U32, .offset = offsetof(recipes_night_drained, gen), .count = 1},
    {.name = "settled_gen", .scalar = EV_U32, .offset = offsetof(recipes_night_drained, settled_gen), .count = 1},
    {.name = "gross_cents", .scalar = EV_I64, .offset = offsetof(recipes_night_drained, gross_cents), .count = 1},
    {.name = "entries_milli", .scalar = EV_I64, .offset = offsetof(recipes_night_drained, entries_milli), .count = 1},
};

static const ev_field recipes_drained_stock_fields[] = {
    {.name = "stock", .scalar = EV_U32, .offset = offsetof(recipes_drained_stock, stock), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "unit", .scalar = EV_U8, .offset = offsetof(recipes_drained_stock, unit), .count = 1,
     .bounded = true, .low = 0, .high = RECIPES_UNIT_PIECE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(recipes_drained_stock, reserved), .count = 3},
    {.name = "amount_milli", .scalar = EV_I64, .offset = offsetof(recipes_drained_stock, amount_milli), .count = 1},
};

const ev_entry recipes_night_drained_entry = {
    .name = "recipes.night_drained", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(recipes_night_drained),
    .fields = recipes_night_drained_fields,
    .field_count = sizeof recipes_night_drained_fields / sizeof recipes_night_drained_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = RECIPES_DRAINED_MAX * sizeof(recipes_drained_stock),
    .tail_record_bytes = sizeof(recipes_drained_stock), .tail_fields = recipes_drained_stock_fields,
    .tail_field_count = sizeof recipes_drained_stock_fields / sizeof recipes_drained_stock_fields[0]};

static const ev_entry *const recipes_entries[] = {
    &recipes_recipe_set_entry, &recipes_recipe_dropped_entry, &recipes_size_set_entry, &clock_tick_entry,
    &call_asked_entry, &call_reply_entry, &declare_row_entry, &clock_wake_entry, &recipes_night_drained_entry};

static const ev_catalog *const recipes_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog recipes_catalog = {
    .name = "trade.recipes",
    .scope = RECIPES_SCOPE,
    .entries = recipes_entries,
    .entry_count = sizeof recipes_entries / sizeof recipes_entries[0],
    .libraries = recipes_libraries,
    .library_count = sizeof recipes_libraries / sizeof recipes_libraries[0],
};
