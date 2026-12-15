#ifndef SYSTEMS_TRADE_SUPPLY_CATALOG_SUPPLY_CATALOG_H
#define SYSTEMS_TRADE_SUPPLY_CATALOG_SUPPLY_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    SUPPLY_SCOPE = 3,
    SUPPLY_SUPPLIER_SET = SUPPLY_SCOPE * EV_SCOPE_KINDS + 0,
    SUPPLY_ARTICLE_SET = SUPPLY_SCOPE * EV_SCOPE_KINDS + 1,
    SUPPLY_PRICES_SET = SUPPLY_SCOPE * EV_SCOPE_KINDS + 2,
    SUPPLY_CLOCK_TICK = SUPPLY_SCOPE * EV_SCOPE_KINDS + 3,
    SUPPLY_CALL_ASKED = SUPPLY_SCOPE * EV_SCOPE_KINDS + 4,
    SUPPLY_CALL_REPLY = SUPPLY_SCOPE * EV_SCOPE_KINDS + 5,
    SUPPLY_DECLARE_ROW = SUPPLY_SCOPE * EV_SCOPE_KINDS + 6,
    SUPPLY_CLOCK_WAKE = SUPPLY_SCOPE * EV_SCOPE_KINDS + 7
};

enum { SUPPLY_ENTRY_COUNT = 8, SUPPLY_LIBRARY_COUNT = 3, SUPPLY_TOOLS = 9 };

enum {
    SUPPLY_TOOL_SUPPLIERS = 0,
    SUPPLY_TOOL_SET_SUPPLIER = 1,
    SUPPLY_TOOL_ARTICLES = 2,
    SUPPLY_TOOL_SET_ARTICLE = 3,
    SUPPLY_TOOL_SUBMIT_PRICES = 4,
    SUPPLY_TOOL_PRICES = 5,
    SUPPLY_TOOL_RESTOCK = 6,
    SUPPLY_TOOL_CONTRIBUTION = 7,
    SUPPLY_TOOL_ORDER = 8
};

enum {
    SUPPLY_EIK_BYTES = 13,
    SUPPLY_NAME_BYTES = 48,
    SUPPLY_CODE_BYTES = 24,
    SUPPLY_ROWS_MAX = 64,
    SUPPLY_PACK_MILLI_MAX = 100000000,
    SUPPLY_PRICE_CENTS_MAX = 100000000,
    SUPPLY_VAT_PERMILLE_MAX = 1000,
    SUPPLY_UNIT_ML = 1,
    SUPPLY_UNIT_PIECE = 2,
    SUPPLY_SOURCE_LIST = 1,
    SUPPLY_SOURCE_INVOICE = 2,
    SUPPLY_DAY_MIN = 10957,
    SUPPLY_DAY_MAX = 47481
};

typedef struct supply_supplier_set {
    char eik[SUPPLY_EIK_BYTES];
    char name[SUPPLY_NAME_BYTES];
    uint8_t reserved[3];
} supply_supplier_set;

typedef struct supply_article_set {
    char eik[SUPPLY_EIK_BYTES];
    char code[SUPPLY_CODE_BYTES];
    char name[SUPPLY_NAME_BYTES];
    uint8_t unit;
    uint8_t reserved[2];
    int32_t pack_milli;
    uint32_t stock;
} supply_article_set;

typedef struct supply_prices_set {
    char eik[SUPPLY_EIK_BYTES];
    uint8_t source;
    uint8_t count;
    uint8_t reserved;
    int32_t effective;
    uint8_t reserved_tail[4];
} supply_prices_set;

typedef struct supply_price_row {
    char code[SUPPLY_CODE_BYTES];
    int32_t net_pack_cents;
    uint16_t vat_permille;
    uint8_t reserved[2];
} supply_price_row;

_Static_assert(sizeof(supply_supplier_set) == 64, "supply_supplier_set is 64 bytes");
_Static_assert(sizeof(supply_article_set) == 96, "supply_article_set is 96 bytes");
_Static_assert(sizeof(supply_prices_set) == 24, "supply_prices_set is 24 bytes");
_Static_assert(sizeof(supply_price_row) == 32, "supply_price_row is 32 bytes");

extern const ev_entry supply_supplier_set_entry;
extern const ev_entry supply_article_set_entry;
extern const ev_entry supply_prices_set_entry;
extern const ev_catalog supply_catalog;

extern const declare_tool supply_rows[SUPPLY_TOOLS];
extern const declare_table supply_table;

#endif
