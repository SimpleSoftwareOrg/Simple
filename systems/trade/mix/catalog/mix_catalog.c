#include "systems/trade/mix/catalog/mix_catalog.h"

static const ev_field mix_put_receipt_lines_fields[] = {
    {.name = "receipt", .scalar = EV_U32, .offset = offsetof(mix_put_receipt_lines, receipt), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(mix_put_receipt_lines, night), .count = 1,
     .bounded = true, .low = MIX_NIGHT_MIN, .high = MIX_NIGHT_MAX},
    {.name = "complete_utc", .scalar = EV_I64, .offset = offsetof(mix_put_receipt_lines, complete_utc), .count = 1},
    {.name = "total_cents", .scalar = EV_I32, .offset = offsetof(mix_put_receipt_lines, total_cents), .count = 1,
     .bounded = true, .low = -MIX_TOTAL_CENTS_MAX, .high = MIX_TOTAL_CENTS_MAX},
    {.name = "cash_register", .scalar = EV_U8, .offset = offsetof(mix_put_receipt_lines, cash_register), .count = 1,
     .bounded = true, .low = MIX_REG_DOOR, .high = MIX_REG_OTHER},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(mix_put_receipt_lines, status), .count = 1,
     .bounded = true, .low = MIX_STATUS_NORMAL, .high = MIX_STATUS_OTHER},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(mix_put_receipt_lines, kind), .count = 1,
     .bounded = true, .low = MIX_KIND_SALE, .high = MIX_KIND_OTHER},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(mix_put_receipt_lines, flags), .count = 1,
     .bounded = true, .low = 0, .high = MIX_FLAGS_ALL},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(mix_put_receipt_lines, part), .count = 1,
     .bounded = true, .low = 0, .high = MIX_PARTS_MAX - 1},
    {.name = "parts", .scalar = EV_U8, .offset = offsetof(mix_put_receipt_lines, parts), .count = 1,
     .bounded = true, .low = 1, .high = MIX_PARTS_MAX},
    {.name = "line_count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(mix_put_receipt_lines, line_count),
     .count = 1, .bounded = true, .low = 0, .high = MIX_LINES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mix_put_receipt_lines, reserved), .count = 5},
};

static const ev_field mix_receipt_line_fields[] = {
    {.name = "inventory", .scalar = EV_CHAR, .offset = offsetof(mix_receipt_line, inventory), .count = MIX_INVENTORY_BYTES},
    {.name = "quantity_milli", .scalar = EV_I32, .offset = offsetof(mix_receipt_line, quantity_milli), .count = 1,
     .bounded = true, .low = -MIX_QUANTITY_MILLI_MAX, .high = MIX_QUANTITY_MILLI_MAX},
    {.name = "unit_cents", .scalar = EV_I32, .offset = offsetof(mix_receipt_line, unit_cents), .count = 1,
     .bounded = true, .low = -MIX_UNIT_CENTS_MAX, .high = MIX_UNIT_CENTS_MAX},
    {.name = "line_cents", .scalar = EV_I32, .offset = offsetof(mix_receipt_line, line_cents), .count = 1,
     .bounded = true, .low = -MIX_LINE_CENTS_MAX, .high = MIX_LINE_CENTS_MAX},
    {.name = "line_status", .scalar = EV_U8, .offset = offsetof(mix_receipt_line, line_status), .count = 1,
     .bounded = true, .low = MIX_STATUS_NORMAL, .high = MIX_STATUS_OTHER},
    {.name = "line_flags", .scalar = EV_U8, .offset = offsetof(mix_receipt_line, line_flags), .count = 1,
     .bounded = true, .low = 0, .high = MIX_LINE_FLAGS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mix_receipt_line, reserved), .count = 2},
};

const ev_entry mix_put_receipt_lines_entry = {
    .name = "mix.put_receipt_lines", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mix_put_receipt_lines),
    .fields = mix_put_receipt_lines_fields,
    .field_count = sizeof mix_put_receipt_lines_fields / sizeof mix_put_receipt_lines_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = MIX_LINES_MAX * sizeof(mix_receipt_line),
    .tail_record_bytes = sizeof(mix_receipt_line), .tail_fields = mix_receipt_line_fields,
    .tail_field_count = sizeof mix_receipt_line_fields / sizeof mix_receipt_line_fields[0]};

static const ev_field mix_night_sold_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(mix_night_sold, night), .count = 1,
     .bounded = true, .low = MIX_NIGHT_MIN, .high = MIX_NIGHT_MAX},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(mix_night_sold, count), .count = 1,
     .bounded = true, .low = 0, .high = MIX_SOLD_MAX},
    {.name = "final", .scalar = EV_U8, .offset = offsetof(mix_night_sold, final), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mix_night_sold, reserved), .count = 1},
};

static const ev_field mix_sold_product_fields[] = {
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(mix_sold_product, pos_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "quantity_milli", .scalar = EV_I32, .offset = offsetof(mix_sold_product, quantity_milli), .count = 1},
    {.name = "cents", .scalar = EV_I64, .offset = offsetof(mix_sold_product, cents), .count = 1},
};

const ev_entry mix_night_sold_entry = {
    .name = "mix.night_sold", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mix_night_sold),
    .fields = mix_night_sold_fields,
    .field_count = sizeof mix_night_sold_fields / sizeof mix_night_sold_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = MIX_SOLD_MAX * sizeof(mix_sold_product),
    .tail_record_bytes = sizeof(mix_sold_product), .tail_fields = mix_sold_product_fields,
    .tail_field_count = sizeof mix_sold_product_fields / sizeof mix_sold_product_fields[0]};

static const ev_field mix_backfill_wanted_fields[] = {
    {.name = "from_night", .scalar = EV_I32, .offset = offsetof(mix_backfill_wanted, from_night), .count = 1,
     .bounded = true, .low = MIX_NIGHT_MIN, .high = MIX_NIGHT_MAX},
    {.name = "to_night", .scalar = EV_I32, .offset = offsetof(mix_backfill_wanted, to_night), .count = 1,
     .bounded = true, .low = MIX_NIGHT_MIN, .high = MIX_NIGHT_MAX},
};

const ev_entry mix_backfill_wanted_entry = {
    .name = "mix.backfill_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mix_backfill_wanted),
    .fields = mix_backfill_wanted_fields,
    .field_count = sizeof mix_backfill_wanted_fields / sizeof mix_backfill_wanted_fields[0]};

static const ev_field mix_entries_set_fields[] = {
    {.name = "pos_ids", .scalar = EV_U32, .offset = offsetof(mix_entries_set, pos_ids), .count = MIX_ENTRIES_MAX},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(mix_entries_set, count), .count = 1, .bounded = true, .low = 0,
     .high = MIX_ENTRIES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mix_entries_set, reserved), .count = 3},
};

const ev_entry mix_entries_set_entry = {
    .name = "mix.entries_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mix_entries_set),
    .fields = mix_entries_set_fields,
    .field_count = sizeof mix_entries_set_fields / sizeof mix_entries_set_fields[0]};

static const ev_field mix_scheme_set_fields[] = {
    {.name = "series", .scalar = EV_U8, .offset = offsetof(mix_scheme_set, series), .count = MIX_SERIES_BYTES},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(mix_scheme_set, night), .count = 1, .bounded = true, .low = 0,
     .high = MIX_NIGHT_MAX},
    {.name = "from_night", .scalar = EV_I32, .offset = offsetof(mix_scheme_set, from_night), .count = 1, .bounded = true, .low = 0,
     .high = MIX_NIGHT_MAX},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(mix_scheme_set, count), .count = 1,
     .bounded = true, .low = 0, .high = MIX_SCHEME_ROWS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mix_scheme_set, reserved), .count = 7},
};

static const ev_field mix_scheme_row_fields[] = {
    {.name = "who", .scalar = EV_CHAR, .offset = offsetof(mix_scheme_row, who), .count = MIX_SCHEME_WHO_BYTES},
    {.name = "pos_id", .scalar = EV_U32, .offset = offsetof(mix_scheme_row, pos_id), .count = 1},
    {.name = "price_cents", .scalar = EV_I32, .offset = offsetof(mix_scheme_row, price_cents), .count = 1, .bounded = true,
     .low = MIX_SCHEME_ANY_PRICE, .high = MIX_SCHEME_PRICE_MAX},
    {.name = "visitors", .scalar = EV_U8, .offset = offsetof(mix_scheme_row, visitors), .count = 1, .bounded = true, .low = 1,
     .high = MIX_SCHEME_VISITORS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mix_scheme_row, reserved), .count = 3},
};

const ev_entry mix_scheme_set_entry = {
    .name = "mix.scheme_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mix_scheme_set),
    .fields = mix_scheme_set_fields,
    .field_count = sizeof mix_scheme_set_fields / sizeof mix_scheme_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = MIX_SCHEME_ROWS_MAX * sizeof(mix_scheme_row),
    .tail_record_bytes = sizeof(mix_scheme_row), .tail_fields = mix_scheme_row_fields,
    .tail_field_count = sizeof mix_scheme_row_fields / sizeof mix_scheme_row_fields[0]};

static const ev_field mix_free_set_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(mix_free_set, night), .count = 1,
     .bounded = true, .low = MIX_NIGHT_MIN, .high = MIX_NIGHT_MAX},
    {.name = "people", .scalar = EV_U16, .offset = offsetof(mix_free_set, people), .count = 1,
     .bounded = true, .low = 0, .high = MIX_FREE_PEOPLE_MAX},
    {.name = "reason_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(mix_free_set, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MIX_FREE_REASON_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mix_free_set, reserved), .count = 1},
};

const ev_entry mix_free_set_entry = {
    .name = "mix.free_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mix_free_set),
    .fields = mix_free_set_fields,
    .field_count = sizeof mix_free_set_fields / sizeof mix_free_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MIX_FREE_REASON_MAX};

static const ev_entry *const mix_entries[] = {&mix_put_receipt_lines_entry, &clock_tick_entry, &call_asked_entry, &call_reply_entry,
                                              &declare_row_entry, &clock_wake_entry, &mix_night_sold_entry,
                                              &mix_backfill_wanted_entry, &mix_entries_set_entry, &mix_scheme_set_entry,
                                              &mix_free_set_entry};

static const ev_catalog *const mix_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog mix_catalog = {
    .name = "trade.mix",
    .scope = MIX_SCOPE,
    .entries = mix_entries,
    .entry_count = sizeof mix_entries / sizeof mix_entries[0],
    .libraries = mix_libraries,
    .library_count = sizeof mix_libraries / sizeof mix_libraries[0],
};
