#ifndef SYSTEMS_TRADE_RECIPES_CATALOG_RECIPES_CATALOG_H
#define SYSTEMS_TRADE_RECIPES_CATALOG_RECIPES_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    RECIPES_SCOPE = 2,
    RECIPES_RECIPE_SET = RECIPES_SCOPE * EV_SCOPE_KINDS + 0,
    RECIPES_RECIPE_DROPPED = RECIPES_SCOPE * EV_SCOPE_KINDS + 1,
    RECIPES_SIZE_SET = RECIPES_SCOPE * EV_SCOPE_KINDS + 2,
    RECIPES_CLOCK_TICK = RECIPES_SCOPE * EV_SCOPE_KINDS + 3,
    RECIPES_CALL_ASKED = RECIPES_SCOPE * EV_SCOPE_KINDS + 4,
    RECIPES_CALL_REPLY = RECIPES_SCOPE * EV_SCOPE_KINDS + 5,
    RECIPES_DECLARE_ROW = RECIPES_SCOPE * EV_SCOPE_KINDS + 6,
    RECIPES_CLOCK_WAKE = RECIPES_SCOPE * EV_SCOPE_KINDS + 7,
    RECIPES_NIGHT_DRAINED = RECIPES_SCOPE * EV_SCOPE_KINDS + 8
};

enum { RECIPES_ENTRY_COUNT = 9, RECIPES_LIBRARY_COUNT = 3, RECIPES_TOOLS = 7 };

enum {
    RECIPES_TOOL_LIST = 0,
    RECIPES_TOOL_GET = 1,
    RECIPES_TOOL_SET = 2,
    RECIPES_TOOL_REMOVE = 3,
    RECIPES_TOOL_SET_SIZE = 4,
    RECIPES_TOOL_MISSING = 5,
    RECIPES_TOOL_DRAIN = 6
};

enum {
    RECIPES_PARTS_MAX = 8,
    RECIPES_AMOUNT_MILLI_MAX = 10000000,
    RECIPES_SIZE_MILLI_MAX = 100000000,
    RECIPES_UNIT_ML = 1,
    RECIPES_UNIT_PIECE = 2,
    RECIPES_DRAINED_MAX = 256,
    RECIPES_NIGHT_MIN = 10957,
    RECIPES_NIGHT_MAX = 47481,
    RECIPES_DRAINED_PARTIAL = 1,
    RECIPES_NIGHT_DRAINED_BYTES = 32
};

typedef struct recipes_recipe_set {
    uint32_t product;
    uint8_t count;
    uint8_t reserved[3];
} recipes_recipe_set;

typedef struct recipes_part {
    uint32_t stock;
    int32_t amount_milli;
} recipes_part;

typedef struct recipes_recipe_dropped {
    uint32_t product;
} recipes_recipe_dropped;

typedef struct recipes_size_set {
    uint32_t stock;
    uint8_t unit;
    uint8_t reserved[3];
    int32_t size_milli;
} recipes_size_set;

typedef struct recipes_night_drained {
    int32_t night;
    uint16_t count;
    uint8_t flags;
    uint8_t reserved;
    uint32_t gen;
    uint32_t settled_gen;
    int64_t gross_cents;
    int64_t entries_milli;
} recipes_night_drained;

typedef struct recipes_drained_stock {
    uint32_t stock;
    uint8_t unit;
    uint8_t reserved[3];
    int64_t amount_milli;
} recipes_drained_stock;

_Static_assert(sizeof(recipes_recipe_set) == 8, "recipes_recipe_set is 8 bytes");
_Static_assert(sizeof(recipes_part) == 8, "recipes_part is 8 bytes");
_Static_assert(sizeof(recipes_recipe_dropped) == 4, "recipes_recipe_dropped is 4 bytes");
_Static_assert(sizeof(recipes_size_set) == 12, "recipes_size_set is 12 bytes");
_Static_assert(sizeof(recipes_night_drained) == RECIPES_NIGHT_DRAINED_BYTES, "recipes_night_drained is 32 bytes");
_Static_assert(sizeof(recipes_drained_stock) == 16, "recipes_drained_stock is 16 bytes");

extern const ev_entry recipes_recipe_set_entry;
extern const ev_entry recipes_recipe_dropped_entry;
extern const ev_entry recipes_size_set_entry;
extern const ev_entry recipes_night_drained_entry;
extern const ev_catalog recipes_catalog;

extern const declare_tool recipes_rows[RECIPES_TOOLS];
extern const declare_table recipes_table;

#endif
