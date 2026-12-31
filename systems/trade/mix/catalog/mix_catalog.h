#ifndef SYSTEMS_TRADE_MIX_CATALOG_MIX_CATALOG_H
#define SYSTEMS_TRADE_MIX_CATALOG_MIX_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    MIX_SCOPE = 1,
    MIX_PUT_RECEIPT_LINES = MIX_SCOPE * EV_SCOPE_KINDS + 0,
    MIX_CLOCK_TICK = MIX_SCOPE * EV_SCOPE_KINDS + 1,
    MIX_CALL_ASKED = MIX_SCOPE * EV_SCOPE_KINDS + 2,
    MIX_CALL_REPLY = MIX_SCOPE * EV_SCOPE_KINDS + 3,
    MIX_DECLARE_ROW = MIX_SCOPE * EV_SCOPE_KINDS + 4,
    MIX_CLOCK_WAKE = MIX_SCOPE * EV_SCOPE_KINDS + 5,
    MIX_NIGHT_SOLD = MIX_SCOPE * EV_SCOPE_KINDS + 6,
    MIX_BACKFILL_WANTED = MIX_SCOPE * EV_SCOPE_KINDS + 7,
    MIX_ENTRIES_SET = MIX_SCOPE * EV_SCOPE_KINDS + 8,
    MIX_SCHEME_SET = MIX_SCOPE * EV_SCOPE_KINDS + 9,
    MIX_FREE_SET = MIX_SCOPE * EV_SCOPE_KINDS + 10
};

enum { MIX_ENTRY_COUNT = 11, MIX_LIBRARY_COUNT = 3, MIX_TOOLS = 12 };

enum {
    MIX_TOOL_STATUS = 0,
    MIX_TOOL_RECEIPTS = 1,
    MIX_TOOL_PRODUCTS = 2,
    MIX_TOOL_CATEGORIES = 3,
    MIX_TOOL_HOURS = 4,
    MIX_TOOL_BACKFILL = 5,
    MIX_TOOL_ATTENDANCE = 6,
    MIX_TOOL_NIGHTS = 7,
    MIX_TOOL_ENTRIES = 8,
    MIX_TOOL_SET_SCHEME = 9,
    MIX_TOOL_SCHEMES = 10,
    MIX_TOOL_SET_FREE = 11,
    MIX_TOOL_COUNT = 12
};

enum {
    MIX_LINES_MAX = 64,
    MIX_INVENTORY_BYTES = 20,
    MIX_QUANTITY_MILLI_MAX = 1000000,
    MIX_UNIT_CENTS_MAX = 100000000,
    MIX_LINE_CENTS_MAX = 1000000000,
    MIX_TOTAL_CENTS_MAX = 1000000000,
    MIX_PARTS_MAX = 16,
    MIX_NIGHT_MIN = 10957,
    MIX_NIGHT_MAX = 47481,
    MIX_SOLD_MAX = 256,
    MIX_NIGHT_SOLD_BYTES = 8,
    MIX_BACKFILL_NIGHTS_MAX = 92,
    MIX_BACKFILL_WANTED_BYTES = 8,
    MIX_ENTRIES_MAX = 8,
    MIX_ENTRIES_SET_BYTES = 36,
    MIX_SCHEME_SET_BYTES = 32,
    MIX_SCHEME_ROW_BYTES = 44,
    MIX_SCHEME_ROWS_MAX = 8,
    MIX_SCHEME_WHO_BYTES = 32,
    MIX_SCHEME_VISITORS_MAX = 10,
    MIX_SCHEME_ANY_PRICE = -1,
    MIX_SCHEME_PRICE_MAX = 100000,
    MIX_SERIES_BYTES = 16,
    MIX_FREE_SET_BYTES = 8,
    MIX_FREE_PEOPLE_MAX = 2000,
    MIX_FREE_REASON_MAX = 200
};

enum { MIX_REG_DOOR = 1, MIX_REG_BAR = 2, MIX_REG_OTHER = 3 };

enum { MIX_STATUS_NORMAL = 1, MIX_STATUS_DELETED = 2, MIX_STATUS_POS_OPEN = 3, MIX_STATUS_TEMP = 4, MIX_STATUS_OTHER = 5 };

enum { MIX_KIND_SALE = 1, MIX_KIND_REFUND = 2, MIX_KIND_OTHER = 3 };

enum { MIX_FLAG_TOTAL_KNOWN = 1, MIX_FLAG_MORE = 2, MIX_FLAGS_ALL = 3 };

enum { MIX_LINE_TIP = 1, MIX_LINE_FLAGS_ALL = 1 };

typedef struct mix_put_receipt_lines {
    uint32_t receipt;
    int32_t night;
    int64_t complete_utc;
    int32_t total_cents;
    uint8_t cash_register;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t part;
    uint8_t parts;
    uint8_t line_count;
    uint8_t reserved[5];
} mix_put_receipt_lines;

typedef struct mix_receipt_line {
    char inventory[MIX_INVENTORY_BYTES];
    int32_t quantity_milli;
    int32_t unit_cents;
    int32_t line_cents;
    uint8_t line_status;
    uint8_t line_flags;
    uint8_t reserved[2];
} mix_receipt_line;

typedef struct mix_night_sold {
    int32_t night;
    uint16_t count;
    uint8_t final;
    uint8_t reserved;
} mix_night_sold;

typedef struct mix_sold_product {
    uint32_t pos_id;
    int32_t quantity_milli;
    int64_t cents;
} mix_sold_product;

typedef struct mix_backfill_wanted {
    int32_t from_night;
    int32_t to_night;
} mix_backfill_wanted;

typedef struct mix_entries_set {
    uint32_t pos_ids[MIX_ENTRIES_MAX];
    uint8_t count;
    uint8_t reserved[3];
} mix_entries_set;

typedef struct mix_scheme_set {
    uint8_t series[MIX_SERIES_BYTES];
    int32_t night;
    int32_t from_night;
    uint8_t count;
    uint8_t reserved[7];
} mix_scheme_set;

typedef struct mix_scheme_row {
    char who[MIX_SCHEME_WHO_BYTES];
    uint32_t pos_id;
    int32_t price_cents;
    uint8_t visitors;
    uint8_t reserved[3];
} mix_scheme_row;

typedef struct mix_free_set {
    int32_t night;
    uint16_t people;
    uint8_t reason_bytes;
    uint8_t reserved;
} mix_free_set;

_Static_assert(sizeof(mix_free_set) == MIX_FREE_SET_BYTES, "mix_free_set is 8 bytes");
_Static_assert(sizeof(mix_scheme_set) == MIX_SCHEME_SET_BYTES, "mix_scheme_set is 32 bytes");
_Static_assert(sizeof(mix_scheme_row) == MIX_SCHEME_ROW_BYTES, "mix_scheme_row is 44 bytes");
_Static_assert(sizeof(mix_entries_set) == MIX_ENTRIES_SET_BYTES, "mix_entries_set is 36 bytes");
_Static_assert(offsetof(mix_entries_set, count) == 32, "count is at 32");
_Static_assert(sizeof(mix_backfill_wanted) == MIX_BACKFILL_WANTED_BYTES, "mix_backfill_wanted is 8 bytes");
_Static_assert(sizeof(mix_night_sold) == MIX_NIGHT_SOLD_BYTES, "mix_night_sold is 8 bytes");
_Static_assert(sizeof(mix_sold_product) == 16, "mix_sold_product is 16 bytes");
_Static_assert(sizeof(mix_put_receipt_lines) == 32, "mix_put_receipt_lines is 32 bytes");
_Static_assert(sizeof(mix_receipt_line) == 36, "mix_receipt_line is 36 bytes");

extern const ev_entry mix_put_receipt_lines_entry;
extern const ev_entry mix_night_sold_entry;
extern const ev_entry mix_backfill_wanted_entry;
extern const ev_entry mix_entries_set_entry;
extern const ev_entry mix_scheme_set_entry;
extern const ev_entry mix_free_set_entry;
extern const ev_catalog mix_catalog;

extern const declare_tool mix_rows[MIX_TOOLS];
extern const declare_table mix_table;

#endif
