#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"
#include "systems/money/pos/view_products/tests/view_products_data_kit.h"

static view_products_scratch vp_read_scratch;
static unsigned char vp_read_place[ROWS_TAIL_MAX];
static unsigned char vp_read_other[ROWS_TAIL_MAX];
static char vp_read_all_ids[41][32];
static char vp_read_page_ids[40][32];

static view_products_read vp_read_make(uint32_t group, uint32_t product, uint32_t before, uint8_t rows) {
    return (view_products_read){.menu = vp_image(), .scratch = &vp_read_scratch,
                                .group = group, .product = product, .before = before, .rows = rows, .owner = true};
}

static bool vp_read_seed_count(uint32_t total) {
    if (!vp_reset() || !vp_group(VP_COCKTAILS, "Cocktails")) return false;
    for (uint32_t index = 0; index < total; index++) {
        char name[32];
        snprintf(name, sizeof name, "Drink %03u", index + 1u);
        if (!vp_item(100u + index, 500, VP_COCKTAILS, name)) return false;
    }
    return true;
}

static bool vp_read_seed_changes(uint32_t total) {
    if (!vp_read_seed_count(total)) return false;
    for (uint32_t index = 0; index < total; index++) {
        if (!vp_update(index + 1u, 100u + index, POS_FIELD_PRICE, 600)) return false;
    }
    return true;
}

static bool vp_read_check_link_col(const rows_table *table, const char *thing) {
    bool found = false;
    if (!rows_table_sound(table) || !rows_table_told(table)) return false;
    for (size_t index = 0; index < table->column_count; index++) {
        const rows_field *col = &table->columns[index];
        if (col->kind != ROWS_COLUMN_LINK) continue;
        if (col->thing == NULL || strcmp(col->thing, thing) != 0) return false;
        found = true;
    }
    return found;
}

static bool vp_read_links_prefixed(const unsigned char *bytes, uint32_t length, const rows_table *table,
                                   const char *prefix) {
    rows_data data;
    rows_place place = {0};
    rows_place bad = {0};
    size_t prefix_len = strlen(prefix);
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&data, bytes, length, table)) return false;
    if (rows_data_unnamed(&data, &bad) || rows_data_idless(&data, &bad)) return false;
    while (rows_data_next(&data, &place)) {
        core_str_t link = rows_data_text(&data, place, core_str_from_cstr("to_product"), digits);
        if (link.ptr == NULL || link.len <= prefix_len || memcmp(link.ptr, prefix, prefix_len) != 0) return false;
    }
    return true;
}

static void vp_read_check_link_tables(ctest_t *test) {
    CHECK(test, vp_read_check_link_col(&view_products_page_table, "product"));
    CHECK(test, vp_read_check_link_col(&view_products_waiting_table, "product"));
}

static void vp_read_test_link_things(ctest_t *test) {
    uint32_t bytes = 0;
    view_products_read read;
    vp_read_check_link_tables(test);
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    read = vp_read_make(0, 0, 0, 40);
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, vp_read_links_prefixed(vp_read_place, bytes, &view_products_page_table, "product:"));
    CHECK(test, view_products_changes_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, vp_read_links_prefixed(vp_read_place, bytes, &view_products_waiting_table, "product:"));
    read.product = vp_key_of(17);
    CHECK(test, view_products_one_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, vp_read_links_prefixed(vp_read_place, bytes, &view_products_page_table, "product:"));
}

static const vp_direct_run *vp_read_handler_data(uint16_t tool, uint32_t key) {
    pos_answered_products answered = vp_answered(tool, POS_OUTCOME_READ);
    vp_direct_input input = {.answered = &answered, .menu = vp_image(), .with_scratch = true};
    answered.call.ticket.conn = view_products_kit_page_conn;
    answered.key = key;
    return vp_direct(&input);
}

static bool vp_read_same_rows(const rows_data *page, const rows_data *told, size_t count) {
    static const char *const names[][2] = {{"id", "id"}, {"to_product", "open"}, {"name", "name"}, {"price_cents", "price"}};
    char left[ROWS_DIGITS_BYTES];
    char right[ROWS_DIGITS_BYTES];
    rows_place ours = {0};
    rows_place theirs = {0};
    while (rows_data_next(page, &ours)) {
        if (!rows_data_next(told, &theirs)) return false;
        for (size_t index = 0; index < count; index++) {
            core_str_t fact = rows_data_text(page, ours, core_str_from_cstr(names[index][0]), left);
            if (!core_str_eq(fact, rows_data_text(told, theirs, core_str_from_cstr(names[index][1]), right))) return false;
        }
    }
    return !rows_data_next(told, &theirs);
}

static void vp_read_check_list_matches(ctest_t *test, uint32_t total, uint32_t rest_want) {
    view_products_read read;
    const vp_direct_run *run;
    rows_data page;
    rows_data told;
    uint32_t bytes = 0;
    CHECK(test, vp_read_seed_count(total));
    read = vp_read_make(0, 0, 0, 40);
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    run = vp_read_handler_data(POS_TOOL_LIST_PRODUCTS, 0);
    CHECK(test, run->reserved_bytes >= CALL_REPLY_BYTES);
    CHECK(test, rows_data_open(&page, vp_read_place, bytes, &view_products_page_table));
    CHECK(test, rows_data_open(&told, run->bytes + CALL_REPLY_BYTES, run->reserved_bytes - CALL_REPLY_BYTES, &view_products_list_table));
    CHECK(test, vp_read_same_rows(&page, &told, 4));
    CHECK_EQ_U64(test, view_products_kit_row_count(&page), total - rest_want);
    CHECK_EQ_U64(test, rows_data_rest(&page, (rows_place){0, bytes}, VIEW_PRODUCTS_SHAPE_PAGE), rest_want);
}

static void vp_read_check_changes_matches(ctest_t *test, uint32_t total, uint32_t rest_want) {
    view_products_read read;
    const vp_direct_run *run;
    rows_data data;
    rows_data told;
    uint32_t bytes = 0;
    CHECK(test, vp_read_seed_changes(total));
    read = vp_read_make(0, 0, 0, 40);
    CHECK(test, view_products_changes_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    run = vp_read_handler_data(POS_TOOL_GET_PRODUCT_CHANGE, 0);
    CHECK(test, run->reserved_bytes >= CALL_REPLY_BYTES);
    CHECK(test, rows_data_open(&data, vp_read_place, bytes, &view_products_waiting_table));
    CHECK(test, rows_data_open(&told, run->bytes + CALL_REPLY_BYTES, run->reserved_bytes - CALL_REPLY_BYTES, &view_products_changes_table));
    CHECK(test, vp_read_same_rows(&data, &told, 3));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, bytes}, VIEW_PRODUCTS_SHAPE_WAITING), rest_want);
}

static void vp_read_test_list_matches_handler(ctest_t *test) {
    vp_read_check_list_matches(test, 0, 0);
    vp_read_check_list_matches(test, 1, 0);
    vp_read_check_list_matches(test, 40, 0);
    vp_read_check_list_matches(test, 41, 1);
}

static void vp_read_test_changes_matches_handler(ctest_t *test) {
    vp_read_check_changes_matches(test, 0, 0);
    vp_read_check_changes_matches(test, 1, 0);
    vp_read_check_changes_matches(test, 40, 0);
    vp_read_check_changes_matches(test, 41, 1);
}

static void vp_read_check_lifecycle_after(ctest_t *test, view_products_read read) {
    rows_data data;
    uint32_t bytes = 0;
    uint32_t before = 9;
    CHECK(test, vp_applied(1, 8, 55));
    CHECK(test, !view_products_list_before(&read, core_str_from_cstr("new-8"), &before));
    CHECK_EQ_U64(test, before, 0);
    read.product = 8u;
    CHECK(test, view_products_one_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, rows_data_open(&data, vp_read_place, bytes, &view_products_page_table));
    CHECK(test, view_products_kit_field_eq(&data, "55", "to_product", "product:55"));
}

static void vp_read_check_group_filter(ctest_t *test) {
    rows_data data;
    uint32_t bytes = 0;
    uint32_t before = 9;
    view_products_read read = vp_read_make(VP_SOFT, 0, 0, 40);
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, rows_data_open(&data, vp_read_place, bytes, &view_products_page_table));
    CHECK(test, view_products_kit_field_eq(&data, "new-8", "name", "Тоник"));
    CHECK(test, !view_products_list_before(&read, core_str_from_cstr("17"), &before));
    CHECK_EQ_U64(test, before, 0);
}

static void vp_read_test_list_filters_and_lifecycle(ctest_t *test) {
    rows_data data;
    uint32_t bytes = 0;
    view_products_read read = vp_read_make(0, 0, 0, 40);
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    CHECK(test, vp_put(&deleted, "Old punch"));
    vp_read_check_group_filter(test);
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, rows_data_open(&data, vp_read_place, bytes, &view_products_page_table));
    CHECK(test, !view_products_kit_field_eq(&data, "70", "id", "70"));
    CHECK(test, !view_products_kit_field_eq(&data, "31", "id", "31"));
    vp_read_check_lifecycle_after(test, read);
}

static bool vp_read_walk_step(const rows_data *data, const rows_table *table, char ids[][32], uint32_t *seen) {
    uint32_t count = view_products_kit_read_page_ids(data, vp_read_page_ids, 40);
    rows_place bad = {0};
    if (rows_data_unnamed(data, &bad) || rows_data_idless(data, &bad)) return false;
    (void)table;
    for (uint32_t index = 0; index < count; index++) {
        memcpy(ids[*seen], vp_read_page_ids[index], 32);
        (*seen)++;
    }
    return count == 7u || count == 6u;
}

static void vp_read_test_list_pagination(ctest_t *test) {
    uint32_t seen = 0;
    uint32_t before = 0;
    uint32_t bytes = 0;
    rows_data data;
    view_products_read read;
    CHECK(test, vp_read_seed_count(41));
    for (uint32_t step = 0; step < 6u; step++) {
        read = vp_read_make(0, 0, before, 7);
        CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
        CHECK(test, rows_data_open(&data, vp_read_place, bytes, &view_products_page_table));
        CHECK(test, vp_read_walk_step(&data, &view_products_page_table, vp_read_all_ids, &seen));
        if (step < 5u) {
            CHECK(test, view_products_list_before(&read, core_str_from_cstr(vp_read_all_ids[seen - 1u]), &before));
            CHECK_EQ_U64(test, before, (step + 1u) * 7u);
        } else {
            CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, bytes}, VIEW_PRODUCTS_SHAPE_PAGE), 0);
            CHECK(test, !view_products_list_before(&read, core_str_from_cstr(vp_read_all_ids[seen - 1u]), &before) && before == 0u);
        }
    }
    CHECK_EQ_U64(test, seen, 41);
    CHECK_EQ_STR(test, vp_read_all_ids[0], "100");
    CHECK_EQ_STR(test, vp_read_all_ids[40], "140");
}

static void vp_read_test_changes_pagination(ctest_t *test) {
    uint32_t seen = 0;
    uint32_t before = 0;
    uint32_t bytes = 0;
    rows_data data;
    view_products_read read;
    CHECK(test, vp_read_seed_changes(41));
    for (uint32_t step = 0; step < 6u; step++) {
        read = vp_read_make(0, 0, before, 7);
        CHECK(test, view_products_changes_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
        CHECK(test, rows_data_open(&data, vp_read_place, bytes, &view_products_waiting_table));
        CHECK(test, vp_read_walk_step(&data, &view_products_waiting_table, vp_read_all_ids, &seen));
        if (step < 5u) {
            CHECK(test, view_products_changes_before(&read, core_str_from_cstr(vp_read_all_ids[seen - 1u]), &before));
            CHECK_EQ_U64(test, before, (step + 1u) * 7u);
        } else {
            CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, bytes}, VIEW_PRODUCTS_SHAPE_WAITING), 0);
            CHECK(test, !view_products_changes_before(&read, core_str_from_cstr(vp_read_all_ids[seen - 1u]), &before) && before == 0u);
        }
    }
    CHECK_EQ_U64(test, seen, 41);
}

static void vp_read_check_group_text(ctest_t *test) {
    uint32_t out = 99;
    CHECK(test, view_products_group_from_text(core_str_from_cstr("17"), &out));
    CHECK_EQ_U64(test, out, 17);
    CHECK(test, view_products_group_from_text(core_str_from_cstr("2147483647"), &out));
    CHECK_EQ_U64(test, out, 0x7FFFFFFFu);
    CHECK(test, view_products_group_from_text(core_str_from_cstr("new-1"), &out));
    CHECK_EQ_U64(test, out, POS_GROUP_LOCAL + 1u);
    CHECK(test, view_products_group_from_text(core_str_from_cstr("new-2147483647"), &out));
    CHECK_EQ_U64(test, out, UINT32_MAX);
    CHECK(test, !view_products_group_from_text(core_str_from_cstr("2147483648"), &out));
    CHECK_EQ_U64(test, out, 0);
    CHECK(test, !view_products_group_from_text(core_str_from_cstr("new-2147483648"), &out));
    CHECK_EQ_U64(test, out, 0);
    CHECK(test, !view_products_group_from_text(core_str_from_cstr("1"), NULL));
}

static void vp_read_check_product_text(ctest_t *test) {
    uint32_t out = 99;
    CHECK(test, view_products_product_from_text(vp_image(), core_str_from_cstr("17"), &out));
    CHECK_EQ_U64(test, out, vp_key_of(17));
    CHECK(test, view_products_product_from_text(vp_image(), core_str_from_cstr("new-8"), &out));
    CHECK_EQ_U64(test, out, 8);
    CHECK(test, view_products_product_from_text(vp_image(), core_str_from_cstr("new-1"), &out));
    CHECK_EQ_U64(test, out, 1);
    CHECK(test, !view_products_product_from_text(vp_image(), core_str_from_cstr("new-9"), &out));
    CHECK_EQ_U64(test, out, 0);
    CHECK(test, !view_products_product_from_text(vp_image(), core_str_from_cstr("999"), &out));
    CHECK_EQ_U64(test, out, 0);
    CHECK(test, !view_products_product_from_text(vp_image(), core_str_from_cstr("4294967296"), &out));
    CHECK_EQ_U64(test, out, 0);
    CHECK(test, !view_products_product_from_text(NULL, core_str_from_cstr("17"), &out));
    CHECK(test, !view_products_product_from_text(vp_image(), core_str_from_cstr("17"), NULL));
}

static void vp_read_test_from_text(ctest_t *test) {
    static const char *const bad_both[] = {"", "0", "01", "+1", "-1", " 1", "1 ", "abc", "1a",
                                           "new-", "new-0", "new-03", "new--1", "new- 3", "new-3 ", "new-a"};
    uint32_t out = 99;
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    vp_read_check_group_text(test);
    vp_read_check_product_text(test);
    for (size_t index = 0; index < sizeof bad_both / sizeof bad_both[0]; index++) {
        core_str_t text = core_str_from_cstr(bad_both[index]);
        CHECK(test, !view_products_group_from_text(text, &out));
        CHECK_EQ_U64(test, out, 0);
        CHECK(test, !view_products_product_from_text(vp_image(), text, &out));
        CHECK_EQ_U64(test, out, 0);
    }
}

static void vp_read_check_roundtrip_ids(ctest_t *test, uint32_t count) {
    uint32_t key = 0;
    CHECK(test, count > 0u);
    for (uint32_t index = 0; index < count; index++) {
        CHECK(test, view_products_product_from_text(vp_image(), core_str_from_cstr(vp_read_page_ids[index]), &key));
        CHECK(test, key != 0u);
    }
}

static void vp_read_test_from_text_roundtrip(ctest_t *test) {
    uint32_t bytes = 0;
    uint32_t count = 0;
    uint32_t key = 0;
    rows_data data;
    view_products_read read;
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    read = vp_read_make(0, 0, 0, 40);
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, rows_data_open(&data, vp_read_place, bytes, &view_products_page_table));
    count = view_products_kit_read_page_ids(&data, vp_read_page_ids, 40);
    vp_read_check_roundtrip_ids(test, count);
    CHECK(test, vp_applied(1, 8, 55));
    CHECK(test, view_products_product_from_text(vp_image(), core_str_from_cstr("new-8"), &key));
    CHECK_EQ_U64(test, key, 8);
    CHECK(test, view_products_product_from_text(vp_image(), core_str_from_cstr("55"), &key));
    CHECK_EQ_U64(test, key, 8);
}

static void vp_read_check_capacity(ctest_t *test, view_products_read read) {
    uint32_t exact = 0;
    uint32_t bytes = 99;
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &exact));
    CHECK(test, exact > 0u);
    CHECK(test, view_products_list_collect(&read, vp_read_other, exact, &bytes));
    CHECK_EQ_U64(test, bytes, exact);
    CHECK(test, !view_products_list_collect(&read, vp_read_other, exact - 1u, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, view_products_changes_collect(&read, vp_read_place, sizeof vp_read_place, &exact));
    CHECK(test, !view_products_changes_collect(&read, vp_read_other, exact - 1u, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, view_products_one_collect(&read, vp_read_place, sizeof vp_read_place, &exact));
    CHECK(test, !view_products_one_collect(&read, vp_read_other, exact - 1u, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

static void vp_read_check_null_refusals(ctest_t *test, view_products_read read) {
    uint32_t bytes = 99;
    uint32_t before = 99;
    view_products_read no_menu = {.scratch = &vp_read_scratch, .rows = 1};
    view_products_read no_scratch = {.menu = vp_image(), .rows = 1};
    CHECK(test, !view_products_list_collect(NULL, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !view_products_list_collect(&read, NULL, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, NULL));
    CHECK(test, !view_products_list_collect(&no_menu, vp_read_place, 64, &bytes));
    CHECK(test, !view_products_list_collect(&no_scratch, vp_read_place, 64, &bytes));
    CHECK(test, !view_products_list_before(&read, core_str_from_cstr("17"), NULL));
    CHECK(test, !view_products_list_before(NULL, core_str_from_cstr("17"), &before));
    CHECK_EQ_U64(test, before, 0);
    CHECK(test, !view_products_changes_before(NULL, core_str_from_cstr("new-8"), &before));
    CHECK_EQ_U64(test, before, 0);
}

static void vp_read_check_row_limits(ctest_t *test, view_products_read read) {
    uint32_t bytes = 99;
    read.rows = 0;
    CHECK(test, !view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !view_products_changes_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, view_products_one_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK(test, bytes > 0u);
    read.rows = 41;
    CHECK(test, !view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !view_products_changes_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

static void vp_read_test_capacity_and_refusals(ctest_t *test) {
    view_products_read read;
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    read = vp_read_make(0, vp_key_of(17), 0, 40);
    vp_read_check_capacity(test, read);
    vp_read_check_null_refusals(test, read);
    vp_read_check_row_limits(test, read);
}

static void vp_read_test_before_edges(ctest_t *test) {
    uint32_t before = 99;
    uint32_t bytes = 0;
    view_products_read read;
    CHECK(test, vp_read_seed_count(3));
    read = vp_read_make(0, 0, 0, 40);
    CHECK(test, view_products_list_before(&read, core_str_from_cstr("100"), &before));
    CHECK_EQ_U64(test, before, 1);
    CHECK(test, view_products_list_before(&read, core_str_from_cstr("101"), &before));
    CHECK_EQ_U64(test, before, 2);
    CHECK(test, !view_products_list_before(&read, core_str_from_cstr("102"), &before));
    CHECK_EQ_U64(test, before, 0);
    CHECK(test, !view_products_list_before(&read, core_str_from_cstr(""), &before));
    CHECK_EQ_U64(test, before, 0);
    CHECK(test, !view_products_list_before(&read, core_str_from_cstr("999"), &before));
    CHECK_EQ_U64(test, before, 0);
    read.before = 3;
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.before = 4;
    CHECK(test, view_products_list_collect(&read, vp_read_place, sizeof vp_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

CTEST_SUITE("view_products_read",
            {"link_things", vp_read_test_link_things},
            {"list_matches_handler", vp_read_test_list_matches_handler},
            {"changes_matches_handler", vp_read_test_changes_matches_handler},
            {"list_filters_and_lifecycle", vp_read_test_list_filters_and_lifecycle},
            {"list_pagination", vp_read_test_list_pagination},
            {"changes_pagination", vp_read_test_changes_pagination},
            {"from_text", vp_read_test_from_text},
            {"from_text_roundtrip", vp_read_test_from_text_roundtrip},
            {"capacity_and_refusals", vp_read_test_capacity_and_refusals},
            {"before_edges", vp_read_test_before_edges})
