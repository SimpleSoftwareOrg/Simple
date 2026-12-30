#include "apps/club/face/tests/invented/invented_menu.h"

#include <string.h>

#include "apps/club/face/tests/invented/invented_calendar_internal.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum {
    INVENTED_MENU_GROUPS_COUNT = 4u,
    INVENTED_MENU_TOTAL_GROUPS = 6u,
    INVENTED_MENU_ITEMS_COUNT = 13u,
    INVENTED_MENU_TOTAL_ITEMS = 16u,
    INVENTED_MENU_HOSTILE_TRIES = INVENTED_HOSTILES,
    INVENTED_MENU_KEY_REFUSED = 7u,
    INVENTED_MENU_KEY_GONE = 14u,
    INVENTED_MENU_PRICE_REFUSED = 390,
    INVENTED_MENU_PRICE_NEW = 380,
    INVENTED_MENU_PRICE_WAIT_CAT = 400,
    INVENTED_MENU_PRICE_REFUSED_CAT = 450,
    INVENTED_MENU_PRICE_FULL = 650,
    INVENTED_MENU_ORDER_REMOVED = 5
};

typedef struct invented_menu_cat_spec {
    uint32_t group;
    int32_t order;
    const char *name;
    const char *stand_name;
} invented_menu_cat_spec;

typedef struct invented_menu_item_spec {
    uint32_t key;
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t first_group;
    uint32_t second_group;
    uint8_t n_groups;
    uint8_t status;
    uint8_t forbid;
    uint8_t reserved;
    const char *name;
} invented_menu_item_spec;

typedef struct invented_menu_local_spec {
    uint32_t change;
    uint32_t key;
    uint32_t group;
    int32_t price_cents;
    const char *name;
} invented_menu_local_spec;

typedef struct invented_menu_text_req {
    invented_words words;
    uint32_t *turn;
    const char *plain;
    char *dest;
    uint32_t capacity;
} invented_menu_text_req;

const invented_family invented_family_menu = {.name = "menu", .steps = NULL, .step_count = 0};

static const char INVENTED_MENU_FULL_BASE[] =
    "\xD0\x9A\xD0\xBE\xD0\xBA\xD1\x82\xD0\xB5\xD0\xB9\xD0\xBB"
    "\xD0\xB8\xD0\xB7\xD0\xBC\xD0\xB8\xD1\x81\xD0\xBB\xD0\xB5"
    "\xD0\xBD\xD0\xB0\xD0\xBF\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB5"
    "\xD1\x80\xD0\xBA\xD0\xB0\xD0\xBD\xD0\xBE";

static const invented_menu_cat_spec INVENTED_MENU_CATS[INVENTED_MENU_GROUPS_COUNT] = {
    {INVENTED_MENU_CAT_LONG, 1, "Long drinks", "Bar Long"},
    {INVENTED_MENU_CAT_BEER, 2, "Beer", "Bar Beer"},
    {INVENTED_MENU_CAT_SOFT, 3, "Soft drinks", "Bar Soft"},
    {INVENTED_MENU_CAT_SNACKS, 4, "Snacks", "Bar Snacks"}};

static const invented_menu_cat_spec INVENTED_MENU_REMOVED_CAT = {
    INVENTED_MENU_CAT_REMOVED, INVENTED_MENU_ORDER_REMOVED, "Seasonal", "Bar Old"};

static const invented_menu_item_spec INVENTED_MENU_ITEMS[INVENTED_MENU_ITEMS_COUNT] = {
    {1u, INVENTED_PROD_GIN_TONIC, 650, INVENTED_MENU_CAT_LONG, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Gin tonic"},
    {2u, INVENTED_PROD_RUM_COLA, 700, INVENTED_MENU_CAT_LONG, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Rum cola"},
    {3u, INVENTED_PROD_MOJITO, 750, INVENTED_MENU_CAT_LONG, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Mojito"},
    {4u, INVENTED_PROD_PILSNER, 450, INVENTED_MENU_CAT_BEER, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Pilsner"},
    {5u, INVENTED_PROD_WHEAT, 500, INVENTED_MENU_CAT_BEER, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Wheat beer"},
    {6u, INVENTED_PROD_STOUT, 550, INVENTED_MENU_CAT_BEER, 0u, 1u, POS_STATUS_NORMAL, 1u, 0u, "Stout"},
    {7u, INVENTED_PROD_LEMONADE, 350, INVENTED_MENU_CAT_SOFT, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Lemonade"},
    {8u, INVENTED_PROD_WATER, 0, INVENTED_MENU_CAT_SOFT, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Tap water"},
    {9u, INVENTED_PROD_CYRILLIC, 420, INVENTED_MENU_CAT_SOFT, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u,
     "\xD0\x94\xD0\xBE\xD0\xBC\xD0\xB0\xD1\x88\xD0\xBD\xD0\xB0"
     "\xD0\xBB\xD0\xB8\xD0\xBC\xD0\xBE\xD0\xBD\xD0\xB0\xD0\xB4"
     "\xD0\xB0\xD1\x81\xD0\xBC\xD0\xB0\xD0\xBB\xD0\xB8\xD0\xBD"
     "\xD0\xB0\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x82\xD0\xB0"},
    {10u, INVENTED_PROD_TWO_CATS, 600, INVENTED_MENU_CAT_LONG, INVENTED_MENU_CAT_BEER, 2u, POS_STATUS_NORMAL, 0u, 0u,
     "Shandy"},
    {11u, INVENTED_PROD_OLD_CAT, 480, INVENTED_MENU_CAT_REMOVED, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Winter punch"},
    {13u, INVENTED_PROD_DELETED, 520, INVENTED_MENU_CAT_BEER, 0u, 1u, POS_STATUS_DELETED, 0u, 0u, "Old ale"},
    {14u, INVENTED_PROD_GONE, 490, INVENTED_MENU_CAT_BEER, 0u, 1u, POS_STATUS_NORMAL, 0u, 0u, "Lost lager"}};

static bool invented_menu_fold(items_menu *menu, uint16_t kind, const void *payload, uint32_t bytes) {
    uint32_t before = menu->n_unapplied;
    ev_head head = {.len = bytes, .kind = kind, .seq = 1u, .time_us = 0};
    invented_calendar_fold_into(&items_module, menu, &head, payload);
    return menu->n_unapplied == before;
}

static bool invented_menu_fill_buf(char *dest, uint32_t capacity, invented_words words, uint32_t number) {
    char staging[POS_REASON_BYTES + 1u];
    core_buf_t room;
    core_str_t text;
    if (capacity > POS_REASON_BYTES || !core_buf_init(&room, staging, capacity + 1u)) {
        return false;
    }
    text = words == INVENTED_HOSTILE ? invented_hostile(number, capacity, &room)
                                     : invented_sentence(INVENTED_LONG, capacity, &room);
    if (core_buf_overflow(&room) || text.len > capacity) {
        return false;
    }
    memset(dest, 0, capacity);
    memcpy(dest, staging, text.len);
    return items_text_ok(dest, capacity);
}

static bool invented_menu_fill_hostile(char *dest, uint32_t capacity, uint32_t *turn) {
    for (uint32_t attempt = 0u; attempt < INVENTED_MENU_HOSTILE_TRIES; attempt++) {
        uint32_t number = (*turn % INVENTED_HOSTILES) + 1u;
        *turn = *turn + 1u;
        if (invented_menu_fill_buf(dest, capacity, INVENTED_HOSTILE, number)) {
            return true;
        }
    }
    return false;
}

static bool invented_menu_write_text(const invented_menu_text_req *req) {
    size_t length;
    if (req->words == INVENTED_HOSTILE) {
        return invented_menu_fill_hostile(req->dest, req->capacity, req->turn);
    }
    if (req->words == INVENTED_LONG) {
        return invented_menu_fill_buf(req->dest, req->capacity, INVENTED_LONG, 0u);
    }
    length = strlen(req->plain);
    if (length > req->capacity) {
        return false;
    }
    memset(req->dest, 0, req->capacity);
    memcpy(req->dest, req->plain, length);
    return items_text_ok(req->dest, req->capacity);
}

static bool invented_menu_add_category(items_menu *menu, const invented_menu_cat_spec *spec, invented_words words,
                                       uint32_t *turn) {
    pos_group group = {.group = spec->group};
    pos_category_set listed = {.group = spec->group, .order = spec->order, .stand = spec->group};
    invented_menu_text_req name_req = {words, turn, spec->name, group.name, sizeof group.name};
    invented_menu_text_req stand_req = {words, turn, spec->stand_name, listed.stand_name, sizeof listed.stand_name};
    if (!invented_menu_write_text(&name_req) || !invented_menu_write_text(&stand_req)) {
        return false;
    }
    return invented_menu_fold(menu, POS_GROUP_SET, &group, sizeof group) &&
           invented_menu_fold(menu, POS_CATEGORY_SET, &listed, sizeof listed);
}

static void invented_menu_write_inv(uint32_t key, char inv[POS_INV_BYTES]) {
    core_buf_t room;
    memset(inv, 0, POS_INV_BYTES);
    if (!core_buf_init(&room, inv, POS_INV_BYTES)) {
        return;
    }
    core_buf_put_str(&room, core_str_from_cstr("SKU-"));
    core_buf_put_u64(&room, key);
}

static bool invented_menu_add_item(items_menu *menu, const invented_menu_item_spec *spec, invented_words words,
                                   uint32_t *turn) {
    pos_item_set item = {.key = spec->key,
                         .pos_id = spec->pos_id,
                         .price_cents = spec->price_cents,
                         .tax_group = INVENTED_MENU_TAX_GROUP,
                         .unit = INVENTED_MENU_UNIT_PIECE,
                         .groups = {spec->first_group, spec->second_group, 0u, 0u},
                         .n_groups = spec->n_groups,
                         .status = spec->status,
                         .forbid = spec->forbid};
    pos_item_named named = {.key = spec->key};
    invented_menu_text_req name_req = {words, turn, spec->name, named.name, sizeof named.name};
    invented_menu_write_inv(spec->key, item.inv);
    if (!invented_menu_write_text(&name_req)) {
        return false;
    }
    return invented_menu_fold(menu, POS_ITEM_SET, &item, sizeof item) &&
           invented_menu_fold(menu, POS_ITEM_NAMED, &named, sizeof named);
}

static bool invented_menu_add_refused(items_menu *menu, invented_words words, uint32_t *turn) {
    pos_change_set change = {
        .change = INVENTED_MENU_CHANGE_REFUSED, .rev = 1u, .key = INVENTED_MENU_KEY_REFUSED,
        .price_cents = INVENTED_MENU_PRICE_REFUSED, .group = INVENTED_MENU_CAT_SOFT,
        .tax_group = INVENTED_MENU_TAX_GROUP, .unit = INVENTED_MENU_UNIT_PIECE,
        .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE};
    pos_failure failed = {.change = INVENTED_MENU_CHANGE_REFUSED, .rev = 1u};
    items_change_info info;
    invented_menu_text_req reason_req = {words, turn, "Price blocked by till", failed.reason, sizeof failed.reason};
    if (!invented_menu_write_text(&reason_req)) {
        return false;
    }
    if (!invented_menu_fold(menu, POS_CHANGE_SET, &change, sizeof change) ||
        !invented_menu_fold(menu, POS_CHANGE_FAILED, &failed, sizeof failed)) {
        return false;
    }
    return items_change_get(menu, INVENTED_MENU_CHANGE_REFUSED, &info) && info.state == POS_STATE_FAILED;
}

static bool invented_menu_add_local_product(items_menu *menu, const invented_menu_local_spec *spec,
                                            invented_words words, uint32_t *turn) {
    pos_change_set change = {.change = spec->change, .rev = 1u, .key = spec->key, .price_cents = spec->price_cents,
                             .group = spec->group, .tax_group = INVENTED_MENU_TAX_GROUP,
                             .unit = INVENTED_MENU_UNIT_PIECE, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL};
    pos_change_named named = {.change = spec->change};
    items_view shown;
    invented_menu_text_req name_req = {words, turn, spec->name, named.name, sizeof named.name};
    if (!invented_menu_write_text(&name_req)) {
        return false;
    }
    if (!invented_menu_fold(menu, POS_CHANGE_SET, &change, sizeof change) ||
        !invented_menu_fold(menu, POS_CHANGE_NAMED, &named, sizeof named)) {
        return false;
    }
    return items_item_view(menu, spec->key, &shown) && shown.pos_id == 0u;
}

static bool invented_menu_add_local_category(items_menu *menu, uint32_t change_id, uint32_t local_key,
                                             invented_menu_text_req *name_req) {
    pos_category_change_set change = {.change = change_id,
                                      .rev = 1u,
                                      .group = POS_GROUP_LOCAL + local_key,
                                      .kind = POS_CHANGE_ADD,
                                      .mask = POS_CATEGORY_FIELDS_ALL};
    name_req->dest = change.name;
    name_req->capacity = sizeof change.name;
    if (!invented_menu_write_text(name_req)) {
        return false;
    }
    return invented_menu_fold(menu, POS_CATEGORY_CHANGE_SET, &change, sizeof change);
}

static bool invented_menu_add_local_categories(items_menu *menu, invented_words words, uint32_t *turn) {
    pos_failure failed = {.change = INVENTED_MENU_CAT_CHANGE_REFUSED, .rev = 1u};
    invented_menu_text_req wait_req = {words, turn, "Mocktails", NULL, 0u};
    invented_menu_text_req ref_req = {words, turn, "Ciders", NULL, 0u};
    invented_menu_text_req why_req = {words, turn, "Category refused by till", failed.reason, sizeof failed.reason};
    if (!invented_menu_add_local_category(menu, INVENTED_MENU_CAT_CHANGE_WAIT, INVENTED_MENU_CAT_WAIT, &wait_req) ||
        !invented_menu_add_local_category(menu, INVENTED_MENU_CAT_CHANGE_REFUSED, INVENTED_MENU_CAT_REFUSED, &ref_req)) {
        return false;
    }
    if (!invented_menu_write_text(&why_req)) {
        return false;
    }
    return invented_menu_fold(menu, POS_CATEGORY_FAILED, &failed, sizeof failed);
}

static bool invented_menu_add_new(items_menu *menu, invented_words words, uint32_t *turn) {
    static const invented_menu_local_spec specs[3] = {
        {INVENTED_MENU_CHANGE_NEW, INVENTED_PROD_NEW_KEY, INVENTED_MENU_CAT_SOFT, INVENTED_MENU_PRICE_NEW,
         "Ginger beer"},
        {INVENTED_MENU_CHANGE_WAIT_CAT, INVENTED_PROD_WAIT_CAT_KEY, POS_GROUP_LOCAL + INVENTED_MENU_CAT_WAIT,
         INVENTED_MENU_PRICE_WAIT_CAT, "Berry fizz"},
        {INVENTED_MENU_CHANGE_REFUSED_CAT, INVENTED_PROD_REFUSED_CAT_KEY, POS_GROUP_LOCAL + INVENTED_MENU_CAT_REFUSED,
         INVENTED_MENU_PRICE_REFUSED_CAT, "Pear cider"}};
    for (uint32_t index = 0u; index < 3u; index++) {
        if (!invented_menu_add_local_product(menu, &specs[index], words, turn)) {
            return false;
        }
    }
    return true;
}

static bool invented_menu_mark_gone(items_menu *menu, uint32_t key) {
    pos_key gone = {.key = key, .reserved = 0u};
    items_view shown;
    if (!invented_menu_fold(menu, POS_ITEM_GONE, &gone, sizeof gone)) {
        return false;
    }
    return items_item_view(menu, key, &shown) && shown.sale == ITEMS_SALE_GONE;
}

static void invented_menu_full_name(uint32_t index, char name[POS_NAME_BYTES + 1u]) {
    unsigned char lead = 0xD0u;
    unsigned char first = 0x90u;
    unsigned char second = 0xB0u;
    memset(name, 0, POS_NAME_BYTES + 1u);
    if (index >= INVENTED_MENU_FULL_COUNT) {
        return;
    }
    first = (0x90u + (index / 10u)) & UINT8_MAX;
    second = (0xB0u + (index % 10u)) & UINT8_MAX;
    memcpy(name, INVENTED_MENU_FULL_BASE, 52u);
    memcpy(name + 52u, &lead, 1u);
    memcpy(name + 53u, &first, 1u);
    memcpy(name + 54u, &lead, 1u);
    memcpy(name + 55u, &second, 1u);
}

static bool invented_menu_put_full_one(items_menu *menu, uint32_t index, char *name, uint32_t *turn) {
    invented_menu_item_spec spec = {.key = index + 1u,
                                    .pos_id = INVENTED_PROD_FULL_FIRST + index,
                                    .price_cents = INVENTED_MENU_PRICE_FULL,
                                    .first_group = INVENTED_MENU_CAT_LONG,
                                    .n_groups = 1u,
                                    .name = name};
    return invented_menu_add_item(menu, &spec, INVENTED_SHORT, turn);
}

static bool invented_menu_fill_full(items_menu *menu) {
    char name[POS_NAME_BYTES + 1u];
    uint32_t turn = 0u;
    if (!invented_menu_add_category(menu, &INVENTED_MENU_CATS[0], INVENTED_SHORT, &turn)) {
        return false;
    }
    for (uint32_t index = 0u; index < INVENTED_MENU_FULL_COUNT; index++) {
        invented_menu_full_name(index, name);
        if (!invented_menu_put_full_one(menu, index, name, &turn)) {
            return false;
        }
    }
    return menu->n_items == INVENTED_MENU_FULL_COUNT && menu->n_groups == 1u;
}

static bool invented_menu_fill_categories(items_menu *menu, invented_words words, uint32_t *turn) {
    for (uint32_t index = 0u; index < INVENTED_MENU_GROUPS_COUNT; index++) {
        if (!invented_menu_add_category(menu, &INVENTED_MENU_CATS[index], words, turn)) {
            return false;
        }
    }
    return invented_menu_add_category(menu, &INVENTED_MENU_REMOVED_CAT, INVENTED_SHORT, turn);
}

static bool invented_menu_fill_items(items_menu *menu, invented_words words, uint32_t *turn) {
    for (uint32_t index = 0u; index < INVENTED_MENU_ITEMS_COUNT; index++) {
        if (!invented_menu_add_item(menu, &INVENTED_MENU_ITEMS[index], words, turn)) {
            return false;
        }
    }
    return true;
}

static bool invented_menu_fill_regular(items_menu *menu, invented_words words) {
    uint32_t turn = 0u;
    pos_group_id drop = {.group = INVENTED_MENU_CAT_REMOVED, .reserved = 0u};
    if (!invented_menu_fill_categories(menu, words, &turn)) {
        return false;
    }
    if (!invented_menu_fill_items(menu, words, &turn)) {
        return false;
    }
    if (!invented_menu_fold(menu, POS_CATEGORY_DROPPED, &drop, sizeof drop) ||
        !invented_menu_mark_gone(menu, INVENTED_MENU_KEY_GONE)) {
        return false;
    }
    if (!invented_menu_add_local_categories(menu, words, &turn) ||
        !invented_menu_add_refused(menu, words, &turn) || !invented_menu_add_new(menu, words, &turn)) {
        return false;
    }
    return menu->n_items == INVENTED_MENU_TOTAL_ITEMS && menu->n_groups == INVENTED_MENU_TOTAL_GROUPS;
}

bool invented_menu_fill(invented_words words, items_menu *menu) {
    if (menu == NULL || !invented_calendar_words_valid(words)) {
        return false;
    }
    memset(menu, 0, sizeof *menu);
    if (words == INVENTED_EMPTY) {
        return true;
    }
    if (words == INVENTED_FULL) {
        return invented_menu_fill_full(menu);
    }
    return invented_menu_fill_regular(menu, words);
}
