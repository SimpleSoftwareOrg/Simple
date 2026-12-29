#ifndef APPS_CLUB_FACE_TESTS_INVENTED_TESTS_INVENTED_BAR_KIT_H
#define APPS_CLUB_FACE_TESTS_INVENTED_TESTS_INVENTED_BAR_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/invented/invented.h"
#include "apps/club/face/tests/invented/invented_knowhow.h"
#include "apps/club/face/tests/invented/invented_menu.h"
#include "apps/club/face/tests/invented/invented_recipes.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"
#include "systems/house/shared/house_roles/house_roles.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"

static const uint64_t INVENTED_BAR_PAGE_CONN = 13835058055282163719u;

enum {
    INVENTED_BAR_REPLY_MAX = 65600u,
    INVENTED_BAR_JSON_MAX = 131072u,
    INVENTED_BAR_ARENA_MAX = 262144u,
    INVENTED_BAR_CLEAN_MAX = 4096u,
    INVENTED_BAR_ARGS_MAX = 256u
};

typedef struct invented_bar_reply {
    unsigned char raw[INVENTED_BAR_REPLY_MAX];
    uint32_t raw_bytes;
    uint32_t commits;
    uint32_t reserves;
    uint16_t kind;
    uint8_t reserved[2];
    call_reply fixed;
    const unsigned char *tail;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t reserved_pad;
} invented_bar_reply;

typedef struct invented_bar_world {
    items_menu menu;
    items_menu menu_copy;
    recipes_book recipes;
    recipes_book recipes_copy;
    recipes_sold_book sold;
    knowhow_book book;
    knowhow_book book_copy;
    knowhow_text text;
    knowhow_text text_copy;
    knowhow_receipts receipts;
    knowhow_receipts receipts_copy;
    house_roles_book roles;
    view_products_scratch products_scratch;
    view_categories_scratch categories_scratch;
    recipes_ask_scratch recipes_scratch;
    knowhow_ask_scratch knowhow_scratch;
    invented_bar_reply reply;
    char json[INVENTED_BAR_JSON_MAX];
    char clean[INVENTED_BAR_CLEAN_MAX];
    unsigned char arena[INVENTED_BAR_ARENA_MAX];
} invented_bar_world;

void invented_bar_seed_roles(invented_bar_world *world);
__attribute__((warn_unused_result)) invented_knowhow_stores invented_bar_stores(invented_bar_world *world);
__attribute__((warn_unused_result)) invented_knowhow_stores invented_bar_copy_stores(invented_bar_world *world);
__attribute__((warn_unused_result)) bool invented_bar_load_all(invented_bar_world *world, invented_words words);

__attribute__((warn_unused_result)) bool invented_bar_ask_products(invented_bar_world *world, uint8_t include_retired);
__attribute__((warn_unused_result)) bool invented_bar_ask_product_changes(invented_bar_world *world, uint32_t key);
__attribute__((warn_unused_result)) bool invented_bar_ask_categories(invented_bar_world *world);
__attribute__((warn_unused_result)) bool invented_bar_ask_recipes(invented_bar_world *world, uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) bool invented_bar_ask_knowhow(invented_bar_world *world, uint16_t tool, uint32_t person, const char *arguments);

__attribute__((warn_unused_result)) bool invented_bar_open_table(const invented_bar_world *world, const rows_table *table, rows_data *data);
__attribute__((warn_unused_result)) bool invented_bar_json_valid(invented_bar_world *world, const rows_data *data);
__attribute__((warn_unused_result)) uint32_t invented_bar_count_rows(const rows_data *data);
__attribute__((warn_unused_result)) bool invented_bar_find_row(const rows_data *data, const char *wanted_id, rows_place *found);
__attribute__((warn_unused_result)) bool invented_bar_cell_eq(const rows_data *data, rows_place place, const char *column, const char *expected);
__attribute__((warn_unused_result)) bool invented_bar_cell_absent(const rows_data *data, rows_place place, const char *column);
__attribute__((warn_unused_result)) bool invented_bar_bytes_contain(const unsigned char *bytes, uint32_t length, const char *needle);
typedef struct invented_bar_subrow_query {
    uint32_t wanted;
    uint16_t shape;
    uint16_t reserved;
} invented_bar_subrow_query;

typedef struct invented_bar_cell_want {
    const char *row_id;
    const char *column;
    const char *value;
} invented_bar_cell_want;

__attribute__((warn_unused_result)) bool invented_bar_expect_cells(const rows_data *data, const invented_bar_cell_want *wants, size_t count);
__attribute__((warn_unused_result)) uint32_t invented_bar_count_lines(core_str_t text);
__attribute__((warn_unused_result)) bool invented_bar_stores_match_copy(const invented_bar_world *world);
__attribute__((warn_unused_result)) bool invented_bar_reply_hides(const invented_bar_reply *reply, const char *first, const char *second);
__attribute__((warn_unused_result)) bool invented_bar_table_ok(invented_bar_world *world, const rows_table *table, uint32_t want_rows, uint64_t want_rest);
__attribute__((warn_unused_result)) uint32_t invented_bar_count_subrows(const rows_data *data, rows_place parent, uint16_t shape);
__attribute__((warn_unused_result)) bool invented_bar_subrow_at(const rows_data *data, rows_place parent, invented_bar_subrow_query query,
                                                                rows_place *found);

#endif
