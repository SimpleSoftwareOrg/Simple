#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/tests/invented/invented.h"
#include "apps/club/face/tests/invented/invented_knowhow.h"
#include "apps/club/face/tests/invented/invented_menu.h"
#include "apps/club/face/tests/invented/invented_recipes.h"
#include "apps/club/face/tests/invented/tests/invented_bar_kit.h"
#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"

static invented_bar_world states_world;

static bool invented_bar_states_range_is(const knowhow_text *text, uint32_t start, uint32_t finish,
                                         unsigned char wanted) {
    if (start > finish || finish > 2097152u) {
        return false;
    }
    for (uint32_t place = start; place < finish; place++) {
        if ((unsigned char)text->pool[place] != wanted) {
            return false;
        }
    }
    return true;
}

static bool invented_bar_states_find_link(const rows_data *data, rows_place parent, const char *wanted_id,
                                          rows_place *found) {
    rows_place candidate = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t index = 0u;
    core_str_t wanted = core_str_from_cstr(wanted_id);
    while (invented_bar_subrow_at(data, parent, (invented_bar_subrow_query){index, KNOWHOW_COLUMNS_SHAPE_LINK, 0u},
                                   &candidate)) {
        core_str_t value = rows_data_text(data, candidate, core_str_from_cstr("id"), digits);
        if (value.ptr != NULL && core_str_eq(value, wanted)) {
            *found = candidate;
            return true;
        }
        index++;
    }
    return false;
}

static void invented_bar_states_test_products(ctest_t *test) {
    static const invented_bar_cell_want list_wants[20] = {
        {"101", "sale", "on_sale"},
        {"101", "sale_words", "On sale"},
        {"101", "sync", "in_the_till"},
        {"101", "sync_words", "In the till"},
        {"106", "sale", "not_on_sale"},
        {"106", "sale_words", "Not on sale now"},
        {"106", "sync", "in_the_till"},
        {"106", "sync_words", "In the till"},
        {"107", "sync", "refused"},
        {"107", "sync_words", "Refused by the till"},
        {"new-12", "sync", "not_yet"},
        {"new-12", "sync_words", "Not in the till yet"},
        {"113", "sale", "deleted"},
        {"113", "sale_words", "Deleted at the till"},
        {"113", "sync", NULL},
        {"113", "sync_words", NULL},
        {"114", "sale", "gone"},
        {"114", "sale_words", "Gone from the till"},
        {"114", "sync", NULL},
        {"114", "sync_words", NULL}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&states_world, INVENTED_SHORT));
    CHECK(test, invented_bar_ask_products(&states_world, 1u));
    CHECK(test, invented_bar_open_table(&states_world, &view_products_list_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, list_wants, 20u));
}

static bool invented_bar_states_one_changes_ok(void) {
    static const invented_bar_cell_want one_wait[4] = {
        {"new-15", "sale", "on_sale"},
        {"new-15", "sale_words", "On sale"},
        {"new-15", "sync", "waits_for_category"},
        {"new-15", "sync_words", "Waiting for its category"}};
    static const invented_bar_cell_want one_refused[5] = {
        {"new-16", "sale", "on_sale"},
        {"new-16", "sale_words", "On sale"},
        {"new-16", "sync", "category_refused"},
        {"new-16", "sync_words", "Its category was refused"},
        {"new-16", "why", "Category refused by till"}};
    rows_data data;
    bool wait_ok = invented_bar_ask_product_changes(&states_world, INVENTED_PROD_WAIT_CAT_KEY) &&
                   invented_bar_open_table(&states_world, &view_products_one_table, &data) &&
                   invented_bar_expect_cells(&data, one_wait, 4u);
    return wait_ok && invented_bar_ask_product_changes(&states_world, INVENTED_PROD_REFUSED_CAT_KEY) &&
           invented_bar_open_table(&states_world, &view_products_one_table, &data) &&
           invented_bar_expect_cells(&data, one_refused, 5u);
}

static void invented_bar_states_test_product_changes(ctest_t *test) {
    static const invented_bar_cell_want change_wants[11] = {
        {"107", "sync", "refused"},
        {"107", "sync_words", "Refused by the till"},
        {"107", "why", "Price blocked by till"},
        {"new-12", "sync", "not_yet"},
        {"new-12", "sync_words", "Not in the till yet"},
        {"new-12", "why", NULL},
        {"new-15", "sync", "waits_for_category"},
        {"new-15", "sync_words", "Waiting for its category"},
        {"new-16", "sync", "category_refused"},
        {"new-16", "sync_words", "Its category was refused"},
        {"new-16", "why", "Category refused by till"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&states_world, INVENTED_SHORT));
    CHECK(test, invented_bar_ask_product_changes(&states_world, 0u));
    CHECK(test, invented_bar_open_table(&states_world, &view_products_changes_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, change_wants, 11u));
    CHECK(test, invented_bar_states_one_changes_ok());
}

static void invented_bar_states_test_categories(ctest_t *test) {
    static const invented_bar_cell_want cat_wants[7] = {
        {"10", "sync", "in_the_till"},
        {"10", "sync_words", "In the till"},
        {"new-1", "sync", "not_yet"},
        {"new-1", "sync_words", "Not in the till yet"},
        {"new-2", "sync", "refused"},
        {"new-2", "sync_words", "Refused by the till"},
        {"new-2", "why", "Category refused by till"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&states_world, INVENTED_SHORT));
    CHECK(test, invented_bar_ask_categories(&states_world));
    CHECK(test, invented_bar_open_table(&states_world, &view_categories_list_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, cat_wants, 7u));
}

static void invented_bar_states_test_recipes(ctest_t *test) {
    static const invented_bar_cell_want list_wants[8] = {
        {"501", "state", "stock_item"},
        {"501", "state_words", "Stock item"},
        {"108", "state", "no_recipe_yet"},
        {"108", "state_words", "No recipe yet"},
        {"110", "state", "uses_no_stock"},
        {"110", "state_words", "Uses no stock"},
        {"101", "state", "recipe"},
        {"101", "state_words", "Recipe"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&states_world, INVENTED_SHORT));
    CHECK(test, invented_bar_ask_recipes(&states_world, RECIPES_TOOL_LIST, "{}"));
    CHECK(test, invented_bar_open_table(&states_world, &recipes_ask_product_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, list_wants, 8u));
}

static bool invented_bar_states_knowhow_owner_ok(void) {
    static const invented_bar_cell_want owner_wants[8] = {
        {"101", "access", "staff"},
        {"101", "access_words", "Staff"},
        {"101", "check", "checked"},
        {"101", "check_words", "Checked"},
        {"102", "check", "not_checked"},
        {"102", "check_words", "Not checked for 180 days"},
        {"103", "access", "owners_only"},
        {"103", "access_words", "Owners only"}};
    static const invented_bar_cell_want absent_check[2] = {
        {"103", "check", NULL},
        {"103", "check_words", NULL}};
    rows_data data;
    return invented_bar_ask_knowhow(&states_world, KNOWHOW_TOOL_LIST, 1u, "{}") &&
           invented_bar_open_table(&states_world, &knowhow_columns_list_table, &data) &&
           invented_bar_expect_cells(&data, owner_wants, 8u) &&
           invented_bar_expect_cells(&data, absent_check, 2u);
}

static bool invented_bar_states_knowhow_get_ok(void) {
    static const invented_bar_cell_want arch_wants[2] = {
        {"104", "state", "archived"},
        {"104", "state_words", "Archived"}};
    static const invented_bar_cell_want open_wants[2] = {
        {"101", "state", NULL},
        {"101", "state_words", NULL}};
    rows_data data;
    bool get_arch = invented_bar_ask_knowhow(&states_world, KNOWHOW_TOOL_GET, 1u, "{\"article\":104}") &&
                    invented_bar_open_table(&states_world, &knowhow_columns_get_table, &data) &&
                    invented_bar_expect_cells(&data, arch_wants, 2u);
    return get_arch && invented_bar_ask_knowhow(&states_world, KNOWHOW_TOOL_GET, 1u, "{\"article\":101}") &&
           invented_bar_open_table(&states_world, &knowhow_columns_get_table, &data) &&
           invented_bar_expect_cells(&data, open_wants, 2u);
}

static bool invented_bar_states_knowhow_links_ok(void) {
    rows_data data;
    rows_place row = {0};
    rows_place link_open = {0};
    rows_place link_arch = {0};
    if (!invented_bar_ask_knowhow(&states_world, KNOWHOW_TOOL_GET, 1u, "{\"article\":102}") ||
        !invented_bar_open_table(&states_world, &knowhow_columns_get_table, &data) ||
        !invented_bar_find_row(&data, "102", &row)) {
        return false;
    }
    return invented_bar_states_find_link(&data, row, "101", &link_open) &&
           invented_bar_cell_absent(&data, link_open, "state") &&
           invented_bar_cell_absent(&data, link_open, "state_words") &&
           invented_bar_states_find_link(&data, row, "104", &link_arch) &&
           invented_bar_cell_eq(&data, link_arch, "state", "archived") &&
           invented_bar_cell_eq(&data, link_arch, "state_words", "Archived");
}

static bool invented_bar_states_knowhow_read_ok(uint32_t person, const invented_bar_cell_want *wants, size_t count) {
    rows_data data;
    return invented_bar_ask_knowhow(&states_world, KNOWHOW_TOOL_LIST, person, "{}") &&
           invented_bar_open_table(&states_world, &knowhow_columns_list_table, &data) &&
           invented_bar_expect_cells(&data, wants, count);
}

static void invented_bar_states_test_knowhow(ctest_t *test) {
    static const invented_bar_cell_want read_wants[4] = {
        {"101", "read", "read"},
        {"101", "read_words", "Read"},
        {"105", "read", NULL},
        {"105", "read_words", NULL}};
    static const invented_bar_cell_want must_wants[2] = {
        {"101", "read", "must_read"},
        {"101", "read_words", "Must read"}};
    CHECK(test, invented_bar_load_all(&states_world, INVENTED_SHORT));
    CHECK(test, invented_bar_states_knowhow_owner_ok());
    CHECK(test, invented_bar_states_knowhow_get_ok());
    CHECK(test, invented_bar_states_knowhow_links_ok());
    CHECK(test, invented_bar_states_knowhow_read_ok(2u, read_wants, 4u));
    CHECK(test, invented_bar_states_knowhow_read_ok(4u, must_wants, 2u));
}

static uint32_t invented_bar_states_fill_to(invented_knowhow_stores *stores, uint32_t target_used) {
    uint32_t before = 0u;
    if (!invented_knowhow_fill(INVENTED_SHORT, stores) || target_used < stores->text->used ||
        target_used > 2097152u) {
        return 0u;
    }
    before = stores->text->used;
    memset(stores->text->pool + before, 'Z', target_used - before);
    stores->text->used = target_used;
    return before;
}

static bool invented_bar_states_refuses_at(invented_knowhow_stores *stores, uint32_t target_used, uint32_t article) {
    uint32_t before = invented_bar_states_fill_to(stores, target_used);
    if (before == 0u || invented_knowhow_put_plain(stores, article, "Over", "Body")) {
        return false;
    }
    return stores->text->used == target_used &&
           invented_bar_states_range_is(stores->text, before, target_used, 'Z') &&
           invented_bar_states_range_is(stores->text, target_used, 2097152u, 0u);
}

static void invented_bar_states_test_stage_overlap(ctest_t *test) {
    invented_knowhow_stores stores = invented_bar_stores(&states_world);
    uint32_t before = invented_bar_states_fill_to(&stores, 1977125u);
    CHECK(test, before > 0u);
    CHECK(test, invented_knowhow_put_plain(&stores, 900u, "Edge", "Body"));
    CHECK_EQ_U64(test, states_world.text.used, 1977143u);
    CHECK(test, invented_bar_states_range_is(&states_world.text, before, 1977125u, 'Z'));
    CHECK(test, invented_bar_states_range_is(&states_world.text, states_world.text.used, 2097152u, 0u));
    CHECK(test, invented_bar_states_refuses_at(&stores, 1977126u, 901u));
    CHECK(test, invented_bar_states_refuses_at(&stores, 2037140u, 902u));
    states_world.text.used = UINT32_MAX;
    CHECK(test, !invented_knowhow_put_plain(&stores, 903u, "Huge", "Body"));
}

static void invented_bar_states_test_tail_zero(ctest_t *test) {
    static const invented_words modes[4] = {
        INVENTED_SHORT, INVENTED_LONG, INVENTED_HOSTILE, INVENTED_FULL};
    invented_knowhow_stores stores = invented_bar_stores(&states_world);
    for (size_t index = 0u; index < 4u; index++) {
        CHECK(test, invented_knowhow_fill(modes[index], &stores));
        CHECK(test, invented_bar_states_range_is(&states_world.text, states_world.text.used, 2097152u, 0u));
    }
}

static bool invented_bar_states_fill_one(invented_words mode, bool copy) {
    invented_knowhow_stores stores = copy ? invented_bar_copy_stores(&states_world) : invented_bar_stores(&states_world);
    items_menu *menu = copy ? &states_world.menu_copy : &states_world.menu;
    recipes_book *recipes = copy ? &states_world.recipes_copy : &states_world.recipes;
    return invented_menu_fill(mode, menu) && invented_recipes_fill(mode, recipes) &&
           invented_knowhow_fill(mode, &stores);
}

static bool invented_bar_states_fill_pair(invented_words mode) {
    bool seeded = invented_bar_states_fill_one(INVENTED_FULL, false) &&
                  invented_bar_states_fill_one(INVENTED_EMPTY, true);
    return seeded && invented_bar_states_fill_one(mode, false) && invented_bar_states_fill_one(mode, true);
}

static void invented_bar_states_test_same_bytes(ctest_t *test) {
    static const invented_words modes[5] = {
        INVENTED_SHORT, INVENTED_LONG, INVENTED_HOSTILE, INVENTED_EMPTY, INVENTED_FULL};
    for (size_t index = 0u; index < 5u; index++) {
        CHECK(test, invented_bar_states_fill_pair(modes[index]));
        CHECK(test, invented_bar_stores_match_copy(&states_world));
    }
}

static uint32_t invented_bar_states_same_names(const items_menu *menu, uint32_t key) {
    items_view one;
    items_view other;
    uint32_t same = 0u;
    if (!items_item_view(menu, key, &one) || one.name.len != POS_NAME_BYTES) return INVENTED_MENU_FULL_COUNT;
    for (uint32_t beside = 1u; beside <= INVENTED_MENU_FULL_COUNT; beside++) {
        if (!items_item_view(menu, beside, &other)) return INVENTED_MENU_FULL_COUNT;
        same += core_str_eq(one.name, other.name) ? 1u : 0u;
    }
    return same;
}

static void invented_bar_states_test_full_names_differ(ctest_t *test) {
    CHECK(test, invented_menu_fill(INVENTED_FULL, &states_world.menu));
    for (uint32_t key = 1u; key <= INVENTED_MENU_FULL_COUNT; key++) {
        CHECK_EQ_U64(test, invented_bar_states_same_names(&states_world.menu, key), 1u);
    }
}

CTEST_SUITE("invented_bar_states",
            {"full_names_differ", invented_bar_states_test_full_names_differ},
            {"products", invented_bar_states_test_products},
            {"product_changes", invented_bar_states_test_product_changes},
            {"categories", invented_bar_states_test_categories},
            {"recipes", invented_bar_states_test_recipes},
            {"knowhow", invented_bar_states_test_knowhow},
            {"stage_overlap", invented_bar_states_test_stage_overlap},
            {"tail_zero", invented_bar_states_test_tail_zero},
            {"same_bytes", invented_bar_states_test_same_bytes})
