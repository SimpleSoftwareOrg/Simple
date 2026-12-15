#include "systems/trade/supply/catalog/supply_catalog.h"

static const ev_field supply_supplier_set_fields[] = {
    {.name = "eik", .scalar = EV_CHAR, .offset = offsetof(supply_supplier_set, eik), .count = SUPPLY_EIK_BYTES},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(supply_supplier_set, name), .count = SUPPLY_NAME_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(supply_supplier_set, reserved), .count = 3},
};

static const ev_field supply_article_set_fields[] = {
    {.name = "eik", .scalar = EV_CHAR, .offset = offsetof(supply_article_set, eik), .count = SUPPLY_EIK_BYTES},
    {.name = "code", .scalar = EV_CHAR, .offset = offsetof(supply_article_set, code), .count = SUPPLY_CODE_BYTES},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(supply_article_set, name), .count = SUPPLY_NAME_BYTES},
    {.name = "unit", .scalar = EV_U8, .offset = offsetof(supply_article_set, unit), .count = 1,
     .bounded = true, .low = SUPPLY_UNIT_ML, .high = SUPPLY_UNIT_PIECE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(supply_article_set, reserved), .count = 2},
    {.name = "pack_milli", .scalar = EV_I32, .offset = offsetof(supply_article_set, pack_milli), .count = 1,
     .bounded = true, .low = 1, .high = SUPPLY_PACK_MILLI_MAX},
    {.name = "stock", .scalar = EV_U32, .offset = offsetof(supply_article_set, stock), .count = 1},
};

static const ev_field supply_prices_set_fields[] = {
    {.name = "eik", .scalar = EV_CHAR, .offset = offsetof(supply_prices_set, eik), .count = SUPPLY_EIK_BYTES},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(supply_prices_set, source), .count = 1,
     .bounded = true, .low = SUPPLY_SOURCE_LIST, .high = SUPPLY_SOURCE_INVOICE},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(supply_prices_set, count), .count = 1,
     .bounded = true, .low = 0, .high = SUPPLY_ROWS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(supply_prices_set, reserved), .count = 1},
    {.name = "effective", .scalar = EV_I32, .offset = offsetof(supply_prices_set, effective), .count = 1,
     .bounded = true, .low = SUPPLY_DAY_MIN, .high = SUPPLY_DAY_MAX},
    {.name = "reserved_tail", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(supply_prices_set, reserved_tail), .count = 4},
};

static const ev_field supply_price_row_fields[] = {
    {.name = "code", .scalar = EV_CHAR, .offset = offsetof(supply_price_row, code), .count = SUPPLY_CODE_BYTES},
    {.name = "net_pack_cents", .scalar = EV_I32, .offset = offsetof(supply_price_row, net_pack_cents), .count = 1,
     .bounded = true, .low = 0, .high = SUPPLY_PRICE_CENTS_MAX},
    {.name = "vat_permille", .scalar = EV_U16, .offset = offsetof(supply_price_row, vat_permille), .count = 1,
     .bounded = true, .low = 0, .high = SUPPLY_VAT_PERMILLE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(supply_price_row, reserved), .count = 2},
};

const ev_entry supply_supplier_set_entry = {
    .name = "supply.supplier_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(supply_supplier_set),
    .fields = supply_supplier_set_fields,
    .field_count = sizeof supply_supplier_set_fields / sizeof supply_supplier_set_fields[0]};

const ev_entry supply_article_set_entry = {
    .name = "supply.article_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(supply_article_set),
    .fields = supply_article_set_fields,
    .field_count = sizeof supply_article_set_fields / sizeof supply_article_set_fields[0]};

const ev_entry supply_prices_set_entry = {
    .name = "supply.prices_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(supply_prices_set),
    .fields = supply_prices_set_fields,
    .field_count = sizeof supply_prices_set_fields / sizeof supply_prices_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = SUPPLY_ROWS_MAX * sizeof(supply_price_row),
    .tail_record_bytes = sizeof(supply_price_row), .tail_fields = supply_price_row_fields,
    .tail_field_count = sizeof supply_price_row_fields / sizeof supply_price_row_fields[0]};

static const ev_entry *const supply_entries[] = {
    &supply_supplier_set_entry, &supply_article_set_entry, &supply_prices_set_entry, &clock_tick_entry,
    &call_asked_entry,          &call_reply_entry,         &declare_row_entry,       &clock_wake_entry};

static const ev_catalog *const supply_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog supply_catalog = {
    .name = "trade.supply",
    .scope = SUPPLY_SCOPE,
    .entries = supply_entries,
    .entry_count = sizeof supply_entries / sizeof supply_entries[0],
    .libraries = supply_libraries,
    .library_count = sizeof supply_libraries / sizeof supply_libraries[0],
};
