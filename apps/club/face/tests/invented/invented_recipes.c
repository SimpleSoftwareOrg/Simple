#include "apps/club/face/tests/invented/invented_recipes.h"

#include <string.h>

#include "apps/club/face/tests/invented/invented_calendar_internal.h"
#include "apps/club/face/tests/invented/invented_menu.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"

enum {
    INVENTED_RECIPES_CATS_COUNT = 5u,
    INVENTED_RECIPES_ITEMS_COUNT = 16u,
    INVENTED_RECIPES_SIZES_COUNT = 7u,
    INVENTED_RECIPES_COUNT = 8u,
    INVENTED_RECIPES_STOCK_PREFIX_LEN = 7u,
    INVENTED_RECIPES_PAYLOAD_BYTES = 80u
};

typedef struct invented_recipes_cat_spec {
    uint32_t group;
    uint8_t is_stock;
    uint8_t reserved[3];
    const char *name;
} invented_recipes_cat_spec;

typedef struct invented_recipes_item_spec {
    uint32_t pos_id;
    uint32_t group;
    uint8_t status;
    uint8_t reserved[3];
    const char *name;
} invented_recipes_item_spec;

typedef struct invented_recipes_size_spec {
    uint32_t stock;
    uint8_t unit;
    uint8_t reserved[3];
    int32_t size_milli;
} invented_recipes_size_spec;

typedef struct invented_recipes_spec {
    uint32_t product;
    uint8_t count;
    uint8_t reserved[3];
    recipes_part parts[RECIPES_PARTS_MAX];
} invented_recipes_spec;

const invented_family invented_family_recipes = {.name = "recipes", .steps = NULL, .step_count = 0};

static const char INVENTED_RECIPES_FULL_BASE[] =
    "\xD0\x9A\xD0\xBE\xD0\xBA\xD1\x82\xD0\xB5\xD0\xB9\xD0\xBB"
    "\xD0\xB8\xD0\xB7\xD0\xBC\xD0\xB8\xD1\x81\xD0\xBB\xD0\xB5"
    "\xD0\xBD\xD0\xB0\xD0\xBF\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB5"
    "\xD1\x80\xD0\xBA\xD0\xB0\xD0\xBD\xD0\xBE";

static const invented_recipes_cat_spec INVENTED_RECIPES_CATS[INVENTED_RECIPES_CATS_COUNT] = {
    {INVENTED_MENU_CAT_LONG, 0u, {0}, "Long drinks"},
    {INVENTED_MENU_CAT_BEER, 0u, {0}, "Beer"},
    {INVENTED_MENU_CAT_SOFT, 0u, {0}, "Soft drinks"},
    {INVENTED_RECIPES_CAT_STOCK_SPIRITS, 1u, {0}, "Stock: Spirits"},
    {INVENTED_RECIPES_CAT_STOCK_MIXERS, 1u, {0}, "Stock: Mixers"}};

static const invented_recipes_item_spec INVENTED_RECIPES_ITEMS[INVENTED_RECIPES_ITEMS_COUNT] = {
    {INVENTED_PROD_GIN_TONIC, INVENTED_MENU_CAT_LONG, POS_STATUS_NORMAL, {0}, "Gin tonic"},
    {INVENTED_PROD_RUM_COLA, INVENTED_MENU_CAT_LONG, POS_STATUS_NORMAL, {0}, "Rum cola"},
    {INVENTED_PROD_MOJITO, INVENTED_MENU_CAT_LONG, POS_STATUS_NORMAL, {0}, "Mojito"},
    {INVENTED_PROD_PILSNER, INVENTED_MENU_CAT_BEER, POS_STATUS_NORMAL, {0}, "Pilsner"},
    {INVENTED_PROD_WHEAT, INVENTED_MENU_CAT_BEER, POS_STATUS_NORMAL, {0}, "Wheat beer"},
    {INVENTED_PROD_STOUT, INVENTED_MENU_CAT_BEER, POS_STATUS_DELETED, {0}, "Stout"},
    {INVENTED_PROD_LEMONADE, INVENTED_MENU_CAT_SOFT, POS_STATUS_NORMAL, {0}, "Lemonade"},
    {INVENTED_PROD_WATER, INVENTED_MENU_CAT_SOFT, POS_STATUS_NORMAL, {0}, "Tap water"},
    {INVENTED_PROD_CYRILLIC, INVENTED_MENU_CAT_SOFT, POS_STATUS_NORMAL, {0},
     "\xD0\x94\xD0\xBE\xD0\xBC\xD0\xB0\xD1\x88\xD0\xBD\xD0\xB0"
     "\xD0\xBB\xD0\xB8\xD0\xBC\xD0\xBE\xD0\xBD\xD0\xB0\xD0\xB4"
     "\xD0\xB0\xD1\x81\xD0\xBC\xD0\xB0\xD0\xBB\xD0\xB8\xD0\xBD"
     "\xD0\xB0\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x82\xD0\xB0"},
    {INVENTED_PROD_TWO_CATS, INVENTED_MENU_CAT_LONG, POS_STATUS_NORMAL, {0}, "Shandy"},
    {INVENTED_PROD_OLD_CAT, INVENTED_MENU_CAT_REMOVED, POS_STATUS_NORMAL, {0}, "Winter punch"},
    {INVENTED_STOCK_GIN, INVENTED_RECIPES_CAT_STOCK_SPIRITS, POS_STATUS_NORMAL, {0}, "House gin"},
    {INVENTED_STOCK_TONIC, INVENTED_RECIPES_CAT_STOCK_MIXERS, POS_STATUS_NORMAL, {0}, "Tonic water"},
    {INVENTED_STOCK_SYRUP, INVENTED_RECIPES_CAT_STOCK_MIXERS, POS_STATUS_NORMAL, {0}, "Sugar syrup"},
    {INVENTED_STOCK_KEG, INVENTED_RECIPES_CAT_STOCK_SPIRITS, POS_STATUS_NORMAL, {0}, "House keg"},
    {INVENTED_STOCK_GARNISH, INVENTED_RECIPES_CAT_STOCK_MIXERS, POS_STATUS_NORMAL, {0}, "Mint sprig"}};

static const invented_recipes_size_spec INVENTED_RECIPES_SIZES[INVENTED_RECIPES_SIZES_COUNT] = {
    {INVENTED_STOCK_GIN, RECIPES_UNIT_ML, {0}, 700000},
    {INVENTED_STOCK_TONIC, RECIPES_UNIT_ML, {0}, 1000000},
    {INVENTED_STOCK_SYRUP, RECIPES_UNIT_ML, {0}, 750000},
    {INVENTED_STOCK_KEG, RECIPES_UNIT_ML, {0}, 30000000},
    {INVENTED_STOCK_REMOVED, RECIPES_UNIT_ML, {0}, 700000},
    {INVENTED_STOCK_EXTRA_ONE, RECIPES_UNIT_ML, {0}, 500000},
    {INVENTED_STOCK_EXTRA_TWO, RECIPES_UNIT_PIECE, {0}, 10000}};

static const invented_recipes_spec INVENTED_RECIPES_BOOK[INVENTED_RECIPES_COUNT] = {
    {INVENTED_PROD_GIN_TONIC, 2u, {0}, {{INVENTED_STOCK_GIN, 50000}, {INVENTED_STOCK_TONIC, 150000}}},
    {INVENTED_PROD_RUM_COLA, 2u, {0}, {{INVENTED_STOCK_GIN, 40000}, {INVENTED_STOCK_SYRUP, 25000}}},
    {INVENTED_PROD_MOJITO,
     8u,
     {0},
     {{INVENTED_STOCK_GIN, 40000},
      {INVENTED_STOCK_TONIC, 100000},
      {INVENTED_STOCK_SYRUP, 20000},
      {INVENTED_STOCK_KEG, 30000},
      {INVENTED_STOCK_GARNISH, 2000},
      {INVENTED_STOCK_REMOVED, 15000},
      {INVENTED_STOCK_EXTRA_ONE, 10000},
      {INVENTED_STOCK_EXTRA_TWO, 1000}}},
    {INVENTED_PROD_PILSNER, 1u, {0}, {{INVENTED_STOCK_KEG, 500000}}},
    {INVENTED_PROD_WHEAT, 1u, {0}, {{INVENTED_STOCK_KEG, 330000}}},
    {INVENTED_PROD_STOUT, 1u, {0}, {{INVENTED_STOCK_KEG, 500000}}},
    {INVENTED_PROD_LEMONADE, 2u, {0}, {{INVENTED_STOCK_SYRUP, 30000}, {INVENTED_STOCK_GARNISH, 1000}}},
    {INVENTED_PROD_TWO_CATS, 0u, {0}, {{0, 0}}}};

static bool invented_recipes_fold(recipes_book *book, uint16_t kind, const void *payload, uint32_t bytes) {
    uint32_t refused_before = book->refused;
    uint32_t full_before = book->recipes_full + book->sizes_full + book->menu_full;
    ev_head head = {.len = bytes, .kind = kind, .seq = 1u, .time_us = 0};
    invented_calendar_fold_into(&recipes_keep_module, book, &head, payload);
    return book->refused == refused_before && (book->recipes_full + book->sizes_full + book->menu_full) == full_before;
}

static bool invented_recipes_fill_prefixed(char *dest, invented_words words, uint32_t *turn) {
    static const char prefix[] = "Stock: ";
    char rest[RECIPES_KEEP_NAME_BYTES];
    uint32_t room_bytes = RECIPES_KEEP_NAME_BYTES - INVENTED_RECIPES_STOCK_PREFIX_LEN;
    uint32_t length = invented_calendar_pick_bytes(rest, room_bytes, words, turn);
    memset(dest, 0, RECIPES_KEEP_NAME_BYTES);
    memcpy(dest, prefix, INVENTED_RECIPES_STOCK_PREFIX_LEN);
    if (length > 0u) {
        memcpy(dest + INVENTED_RECIPES_STOCK_PREFIX_LEN, rest, length);
    }
    return true;
}

typedef struct invented_recipes_name_req {
    char *dest;
    const char *plain;
    uint32_t *turn;
    invented_words words;
    uint8_t keep_stock;
    uint8_t reserved[3];
} invented_recipes_name_req;

static bool invented_recipes_write_name(const invented_recipes_name_req *req) {
    size_t length;
    if (req->words == INVENTED_HOSTILE || req->words == INVENTED_LONG) {
        if (req->keep_stock != 0u) {
            return invented_recipes_fill_prefixed(req->dest, req->words, req->turn);
        }
        memset(req->dest, 0, RECIPES_KEEP_NAME_BYTES);
        (void)invented_calendar_pick_bytes(req->dest, RECIPES_KEEP_NAME_BYTES, req->words, req->turn);
        return true;
    }
    length = strlen(req->plain);
    if (length > RECIPES_KEEP_NAME_BYTES) {
        return false;
    }
    memset(req->dest, 0, RECIPES_KEEP_NAME_BYTES);
    memcpy(req->dest, req->plain, length);
    return true;
}

static bool invented_recipes_add_cat(recipes_book *book, const invented_recipes_cat_spec *spec, invented_words words,
                                     uint32_t *turn) {
    pos_group group = {.group = spec->group};
    invented_recipes_name_req req = {group.name, spec->name, turn, words, spec->is_stock, {0}};
    if (!invented_recipes_write_name(&req)) {
        return false;
    }
    return invented_recipes_fold(book, TRADE_FOREIGN_POS_PUT_CATEGORY_NAME, &group, sizeof group);
}

static bool invented_recipes_add_item(recipes_book *book, const invented_recipes_item_spec *spec, invented_words words,
                                      uint32_t *turn) {
    pos_put_item item = {.pos_id = spec->pos_id,
                         .groups = {spec->group, 0u, 0u, 0u},
                         .n_groups = spec->group == 0u ? 0u : 1u,
                         .status = spec->status};
    pos_put_name named = {.pos_id = spec->pos_id};
    invented_recipes_name_req req = {named.name, spec->name, turn, words, 0u, {0}};
    if (!invented_recipes_write_name(&req)) {
        return false;
    }
    return invented_recipes_fold(book, TRADE_FOREIGN_POS_PUT_ITEM, &item, sizeof item) &&
           invented_recipes_fold(book, TRADE_FOREIGN_POS_PUT_ITEM_NAME, &named, sizeof named);
}

static bool invented_recipes_add_size(recipes_book *book, const invented_recipes_size_spec *spec) {
    recipes_size_set event = {.stock = spec->stock, .unit = spec->unit, .size_milli = spec->size_milli};
    return invented_recipes_fold(book, RECIPES_SIZE_SET, &event, sizeof event);
}

static bool invented_recipes_add_recipe(recipes_book *book, const invented_recipes_spec *spec) {
    unsigned char buffer[INVENTED_RECIPES_PAYLOAD_BYTES];
    recipes_recipe_set event = {.product = spec->product, .count = spec->count};
    uint32_t tail_bytes = (uint32_t)spec->count * (sizeof(recipes_part) & UINT32_MAX);
    uint32_t total = (sizeof event & UINT32_MAX) + tail_bytes;
    if (total > sizeof buffer) {
        return false;
    }
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &event, sizeof event);
    if (tail_bytes > 0u) {
        memcpy(buffer + sizeof event, spec->parts, tail_bytes);
    }
    return invented_recipes_fold(book, RECIPES_RECIPE_SET, buffer, total);
}

static void invented_recipes_full_name(uint32_t index, char name[RECIPES_KEEP_NAME_BYTES + 1u]) {
    unsigned char lead = 0xD0u;
    unsigned char first = 0x90u;
    unsigned char second = 0xB0u;
    memset(name, 0, RECIPES_KEEP_NAME_BYTES + 1u);
    if (index >= INVENTED_RECIPES_FULL_COUNT) {
        return;
    }
    first = (0x90u + (index / 10u)) & UINT8_MAX;
    second = (0xB0u + (index % 10u)) & UINT8_MAX;
    memcpy(name, INVENTED_RECIPES_FULL_BASE, 52u);
    memcpy(name + 52u, &lead, 1u);
    memcpy(name + 53u, &first, 1u);
    memcpy(name + 54u, &lead, 1u);
    memcpy(name + 55u, &second, 1u);
}

static bool invented_recipes_fill_full(recipes_book *book) {
    char name[RECIPES_KEEP_NAME_BYTES + 1u];
    uint32_t turn = 0u;
    invented_recipes_size_spec stock_size = {INVENTED_STOCK_GIN, RECIPES_UNIT_ML, {0}, 700000};
    if (!invented_recipes_add_cat(book, &INVENTED_RECIPES_CATS[0], INVENTED_SHORT, &turn) ||
        !invented_recipes_add_size(book, &stock_size)) {
        return false;
    }
    for (uint32_t index = 0u; index < INVENTED_RECIPES_FULL_COUNT; index++) {
        uint32_t product = INVENTED_PROD_FULL_FIRST + index;
        invented_recipes_full_name(index, name);
        invented_recipes_item_spec item = {product, INVENTED_MENU_CAT_LONG, POS_STATUS_NORMAL, {0}, name};
        invented_recipes_spec recipe = {product, 1u, {0}, {{INVENTED_STOCK_GIN, 50000}}};
        if (!invented_recipes_add_item(book, &item, INVENTED_SHORT, &turn) ||
            !invented_recipes_add_recipe(book, &recipe)) {
            return false;
        }
    }
    return book->item_count == INVENTED_RECIPES_FULL_COUNT && book->recipe_count == INVENTED_RECIPES_FULL_COUNT;
}

static bool invented_recipes_fill_tables(recipes_book *book, invented_words words, uint32_t *turn) {
    for (uint32_t index = 0u; index < INVENTED_RECIPES_CATS_COUNT; index++) {
        if (!invented_recipes_add_cat(book, &INVENTED_RECIPES_CATS[index], words, turn)) {
            return false;
        }
    }
    for (uint32_t index = 0u; index < INVENTED_RECIPES_ITEMS_COUNT; index++) {
        if (!invented_recipes_add_item(book, &INVENTED_RECIPES_ITEMS[index], words, turn)) {
            return false;
        }
    }
    for (uint32_t index = 0u; index < INVENTED_RECIPES_SIZES_COUNT; index++) {
        if (!invented_recipes_add_size(book, &INVENTED_RECIPES_SIZES[index])) {
            return false;
        }
    }
    return true;
}

static bool invented_recipes_fill_regular(recipes_book *book, invented_words words) {
    uint32_t turn = 0u;
    if (!invented_recipes_fill_tables(book, words, &turn)) {
        return false;
    }
    for (uint32_t index = 0u; index < INVENTED_RECIPES_COUNT; index++) {
        if (!invented_recipes_add_recipe(book, &INVENTED_RECIPES_BOOK[index])) {
            return false;
        }
    }
    return book->item_count == INVENTED_RECIPES_ITEMS_COUNT && book->recipe_count == INVENTED_RECIPES_COUNT &&
           book->size_count == INVENTED_RECIPES_SIZES_COUNT;
}

bool invented_recipes_fill(invented_words words, recipes_book *book) {
    if (book == NULL || !invented_calendar_words_valid(words)) {
        return false;
    }
    memset(book, 0, sizeof *book);
    if (words == INVENTED_EMPTY) {
        return true;
    }
    if (words == INVENTED_FULL) {
        return invented_recipes_fill_full(book);
    }
    return invented_recipes_fill_regular(book, words);
}
