#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"
#include "systems/money/pos/view_categories/tests/view_categories_data_kit.h"

static view_categories_scratch vc_read_scratch;
static unsigned char vc_read_place[ROWS_TAIL_MAX];
static unsigned char vc_read_other[ROWS_TAIL_MAX];
static vc_data_reply vc_read_reply;
static char vc_read_all_ids[41][32];
static char vc_read_page_ids[40][32];

static view_categories_read vc_read_make(uint32_t group, uint32_t before, uint8_t rows) {
    return (view_categories_read){.menu = vc_image(), .scratch = &vc_read_scratch,
                                  .before = before, .group = group, .rows = rows};
}

static bool vc_read_seed_count(uint32_t total) {
    if (!vc_reset()) return false;
    for (uint32_t index = 0; index < total; index++) {
        char name[32];
        snprintf(name, sizeof name, "Group %02u", index + 1u);
        if (!vc_group(10u + index, name)) return false;
        if (!vc_category_listed(10u + index, (int32_t)index + 1)) return false;
    }
    return true;
}

static uint32_t vc_read_ids(const rows_data *data, char ids[][32], uint32_t cap) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t count = 0;
    while (rows_data_next(data, &place) && count < cap) {
        core_str_t value = rows_data_text(data, place, core_str_from_cstr("id"), digits);
        if (value.len == 0u || value.len >= 32u) break;
        memcpy(ids[count], value.ptr, value.len);
        ids[count][value.len] = '\0';
        count++;
    }
    return count;
}

static bool vc_read_link_col_ok(void) {
    bool found = false;
    if (!rows_table_sound(&view_categories_page_table)) return false;
    if (!rows_table_told(&view_categories_page_table)) return false;
    for (size_t index = 0; index < view_categories_page_table.column_count; index++) {
        const rows_field *col = &view_categories_page_table.columns[index];
        if (col->kind != ROWS_COLUMN_LINK) continue;
        if (col->thing == NULL || strcmp(col->thing, "group") != 0) return false;
        found = true;
    }
    return found;
}

static bool vc_read_links_prefixed(const unsigned char *bytes, uint32_t length) {
    rows_data data;
    rows_place place = {0};
    rows_place bad = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&data, bytes, length, &view_categories_page_table)) return false;
    if (rows_data_unnamed(&data, &bad) || rows_data_idless(&data, &bad)) return false;
    while (rows_data_next(&data, &place)) {
        core_str_t link = rows_data_text(&data, place, core_str_from_cstr("open"), digits);
        if (link.ptr == NULL || link.len <= 6u || memcmp(link.ptr, "group:", 6u) != 0) return false;
    }
    return true;
}

static void vc_read_test_link_thing(ctest_t *test) {
    view_categories_read read;
    uint32_t bytes = 0;
    CHECK(test, vc_read_link_col_ok());
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_local_category(1, 2, "Patio"));
    read = vc_read_make(0, 0, 40);
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK(test, vc_read_links_prefixed(vc_read_place, bytes));
}

static bool vc_read_same_rows(const rows_data *page, const rows_data *told) {
    static const char *const names[] = {"id", "open", "name", "on_sale"};
    char left[ROWS_DIGITS_BYTES];
    char right[ROWS_DIGITS_BYTES];
    rows_place ours = {0};
    rows_place theirs = {0};
    while (rows_data_next(page, &ours)) {
        if (!rows_data_next(told, &theirs)) return false;
        for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
            core_str_t name = core_str_from_cstr(names[index]);
            if (!core_str_eq(rows_data_text(page, ours, name, left), rows_data_text(told, theirs, name, right))) return false;
        }
    }
    return !rows_data_next(told, &theirs);
}

static void vc_read_check_matches(ctest_t *test, uint32_t total, uint32_t rest_want) {
    view_categories_read read;
    pos_answered_categories answered = vc_data_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ, VC_PAGE_CONN);
    rows_data data;
    uint32_t bytes = 0;
    CHECK(test, vc_read_seed_count(total));
    read = vc_read_make(0, 0, 40);
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK(test, vc_data_call(&answered, "", &vc_read_reply) && vc_data_open_list(&vc_read_reply));
    CHECK(test, rows_data_open(&data, vc_read_place, bytes, &view_categories_page_table));
    CHECK(test, vc_read_same_rows(&data, &vc_read_reply.data));
    CHECK_EQ_U64(test, vc_data_row_count(&data), total - rest_want);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, bytes}, VIEW_CATEGORIES_SHAPE_PAGE), rest_want);
}

static void vc_read_test_matches_handler(ctest_t *test) {
    vc_read_check_matches(test, 0, 0);
    vc_read_check_matches(test, 1, 0);
    vc_read_check_matches(test, 40, 0);
    vc_read_check_matches(test, 41, 1);
}

static const char *vc_read_page_says(uint32_t group) {
    static char words[512];
    rows_data data;
    rows_place place = {0};
    core_buf_t out;
    uint32_t bytes = 0;
    view_categories_read read = vc_read_make(group, 0, 1);
    memset(words, 0, sizeof words);
    if (!view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes)) return "no answer";
    if (bytes == 0u) return "";
    if (!rows_data_open(&data, vc_read_place, bytes, &view_categories_page_table) || !rows_data_next(&data, &place)) return "no row";
    if (!core_buf_init(&out, words, sizeof words - 1u)) return "no room";
    return vc_data_write_row_json(&data, place, &out) ? words : "not written";
}

static void vc_read_test_a_name_that_waits_has_a_note(ctest_t *test) {
    vc_category_spec renamed = {.change = 4, .rev = 1, .group = VC_COCKTAILS, .kind = POS_CHANGE_UPDATE,
                                .mask = POS_CATEGORY_FIELD_NAME, .name = "Long drinks"};
    CHECK(test, vc_listed_menu());
    CHECK_EQ_STR(test, vc_read_page_says(VC_COCKTAILS), "{\"id\":\"5\",\"open\":\"group:5\","
                 "\"name\":\"Cocktails\",\"on_sale\":2,\"end_words\":\"2 on sale\",\"notes\":[]}");
    CHECK(test, vc_category_update(&renamed));
    CHECK_EQ_STR(test, vc_read_page_says(VC_COCKTAILS), "{\"id\":\"5\",\"open\":\"group:5\","
                 "\"name\":\"Long drinks\",\"on_sale\":2,\"end_words\":\"Change not in the till yet\","
                 "\"notes\":[{\"words\":\"Change not in the till yet\"}]}");
    CHECK(test, vc_category_failed(4, "Name is taken"));
    CHECK_EQ_STR(test, vc_read_page_says(VC_COCKTAILS), "{\"id\":\"5\",\"open\":\"group:5\","
                 "\"name\":\"Cocktails\",\"on_sale\":2,\"end_words\":\"2 on sale\",\"notes\":[]}");
}

static void vc_read_test_an_order_that_waits_has_no_note(ctest_t *test) {
    static char before[512];
    vc_category_spec moved = {.change = 4, .rev = 1, .group = VC_COCKTAILS, .order = 9, .kind = POS_CHANGE_UPDATE,
                              .mask = POS_CATEGORY_FIELD_ORDER};
    CHECK(test, vc_listed_menu());
    (void)snprintf(before, sizeof before, "%s", vc_read_page_says(VC_COCKTAILS));
    CHECK(test, vc_category_update(&moved));
    CHECK_EQ_STR(test, vc_read_page_says(VC_COCKTAILS), before);
}

static void vc_read_test_a_category_the_till_lacks_says_so(ctest_t *test) {
    uint32_t local = 0;
    CHECK(test, vc_listed_menu() && vc_local_category(1, 2, "Patio"));
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (items_group_is_local(vc_image()->groups[slot].group)) local = vc_image()->groups[slot].group;
    }
    CHECK(test, local != 0u);
    CHECK_EQ_STR(test, vc_read_page_says(local), "{\"id\":\"new-2\",\"open\":\"group:new-2\","
                 "\"name\":\"Patio\",\"on_sale\":0,\"end_words\":\"Not in the till yet\","
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
    CHECK(test, vc_category_failed(1, "Name is taken"));
    CHECK_EQ_STR(test, vc_read_page_says(local), "{\"id\":\"new-2\",\"open\":\"group:new-2\","
                 "\"name\":\"Patio\",\"on_sale\":0,\"end_words\":\"Not in the till yet\","
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
}

static void vc_read_test_group_filter(ctest_t *test) {
    view_categories_read read;
    rows_data data;
    uint32_t bytes = 0;
    uint32_t before = 9;
    pos_group_id gone = {.group = 99};
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_group(99, "Gone"));
    CHECK(test, vc_fold(POS_CATEGORY_GONE, &gone, sizeof gone));
    read = vc_read_make(VC_COCKTAILS, 0, 40);
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK(test, rows_data_open(&data, vc_read_place, bytes, &view_categories_page_table));
    CHECK_EQ_U64(test, vc_data_row_count(&data), 1);
    CHECK(test, vc_data_cell_eq(&data, (rows_place){0, bytes}, "id", "5"));
    CHECK(test, !view_categories_list_before(&read, core_str_from_cstr("5"), &before));
    CHECK_EQ_U64(test, before, 0);
    read.group = 99;
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.group = 777;
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

static bool vc_read_step(const rows_data *data, char ids[][32], uint32_t *seen) {
    rows_place bad = {0};
    uint32_t count = vc_read_ids(data, vc_read_page_ids, 40);
    if (rows_data_unnamed(data, &bad) || rows_data_idless(data, &bad)) return false;
    for (uint32_t index = 0; index < count; index++) {
        memcpy(ids[*seen], vc_read_page_ids[index], 32);
        (*seen)++;
    }
    return count == 7u || count == 6u;
}

static void vc_read_check_before_edges(ctest_t *test, const view_categories_read *read) {
    uint32_t before = 9;
    CHECK(test, view_categories_list_before(read, core_str_from_cstr(vc_read_all_ids[0]), &before));
    CHECK_EQ_U64(test, before, 1);
    CHECK(test, !view_categories_list_before(read, core_str_from_cstr(""), &before));
    CHECK_EQ_U64(test, before, 0);
    CHECK(test, !view_categories_list_before(read, core_str_from_cstr("999"), &before));
    CHECK_EQ_U64(test, before, 0);
    CHECK(test, !view_categories_list_before(read, core_str_from_cstr(vc_read_all_ids[40]), &before));
    CHECK_EQ_U64(test, before, 0);
}

static void vc_read_test_pagination(ctest_t *test) {
    uint32_t seen = 0;
    uint32_t before = 0;
    uint32_t bytes = 0;
    rows_data data;
    view_categories_read read;
    CHECK(test, vc_read_seed_count(41));
    for (uint32_t step = 0; step < 6u; step++) {
        read = vc_read_make(0, before, 7);
        CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
        CHECK(test, rows_data_open(&data, vc_read_place, bytes, &view_categories_page_table));
        CHECK(test, vc_read_step(&data, vc_read_all_ids, &seen));
        if (step < 5u) {
            CHECK(test, view_categories_list_before(&read, core_str_from_cstr(vc_read_all_ids[seen - 1u]), &before));
            CHECK_EQ_U64(test, before, (step + 1u) * 7u);
        } else {
            CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, bytes}, VIEW_CATEGORIES_SHAPE_PAGE), 0);
        }
    }
    CHECK_EQ_U64(test, seen, 41);
    read = vc_read_make(0, 0, 40);
    vc_read_check_before_edges(test, &read);
}

static void vc_read_check_refusals(ctest_t *test, view_categories_read read) {
    uint32_t bytes = 99;
    uint32_t before = 99;
    CHECK(test, !view_categories_list_collect(NULL, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !view_categories_list_collect(&read, NULL, sizeof vc_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, NULL));
    CHECK(test, !view_categories_list_before(&read, core_str_from_cstr("5"), NULL));
    CHECK(test, !view_categories_list_before(NULL, core_str_from_cstr("5"), &before));
    CHECK_EQ_U64(test, before, 0);
}

static void vc_read_check_bad_fields(ctest_t *test, view_categories_read read) {
    uint32_t bytes = 99;
    view_categories_read no_menu = {.scratch = &vc_read_scratch, .rows = 1};
    view_categories_read no_scratch = {.menu = vc_image(), .rows = 1};
    CHECK(test, !view_categories_list_collect(&no_menu, vc_read_place, 64, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, !view_categories_list_collect(&no_scratch, vc_read_place, 64, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.rows = 0;
    CHECK(test, !view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    read.rows = 41;
    CHECK(test, !view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

static void vc_read_test_capacity_and_refusals(ctest_t *test) {
    uint32_t exact = 0;
    uint32_t bytes = 99;
    view_categories_read read;
    CHECK(test, vc_listed_menu());
    read = vc_read_make(0, 0, 40);
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &exact));
    CHECK(test, exact > 0u);
    CHECK(test, view_categories_list_collect(&read, vc_read_other, exact, &bytes));
    CHECK_EQ_U64(test, bytes, exact);
    CHECK(test, !view_categories_list_collect(&read, vc_read_other, exact - 1u, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    vc_read_check_refusals(test, read);
    vc_read_check_bad_fields(test, read);
    read = vc_read_make(0, 41, 40);
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
}

static const char *vc_read_order(void) {
    static char order[128];
    rows_data data;
    uint32_t bytes = 0;
    view_categories_read read = vc_read_make(0, 0, 40);
    memset(order, 0, sizeof order);
    if (!view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes)) return "no answer";
    if (!rows_data_open(&data, vc_read_place, bytes, &view_categories_page_table)) return "not open";
    uint32_t count = vc_read_ids(&data, vc_read_page_ids, 40);
    for (uint32_t index = 0; index < count; index++) {
        size_t used = strlen(order);
        (void)snprintf(order + used, sizeof order - used, "%s ", vc_read_page_ids[index]);
    }
    return order;
}

static void vc_read_test_groups_with_nothing_on_sale_stand_last(ctest_t *test) {
    uint32_t before = 0;
    CHECK(test, vc_reset() && vc_group(10, "Ale") && vc_group(11, "Beer") && vc_group(12, "Cider") && vc_group(13, "Dry") && vc_group(14, "Extra"));
    CHECK_EQ_STR(test, vc_read_order(), "10 11 12 13 14 ");
    CHECK(test, vc_item(201, 650, 11, "Pale") && vc_item(202, 650, 14, "Olives"));
    CHECK_EQ_STR(test, vc_read_order(), "11 14 10 12 13 ");
    view_categories_read read = vc_read_make(0, 0, 40);
    CHECK(test, view_categories_list_before(&read, core_str_from_cstr("14"), &before));
    CHECK_EQ_U64(test, before, 2);
}

static bool vc_read_end_class_ok(void) {
    const rows_field *col = rows_table_column(&view_categories_page_table, VIEW_CATEGORIES_SHAPE_PAGE,
                                              core_str_from_cstr("end_words"));
    if (col == NULL || col->class != ROWS_CLASS_OPEN) return false;
    for (uint32_t place = 0; place < view_categories_page_table.column_count; place++) {
        if (view_categories_page_table.columns[place].class > col->class) return false;
    }
    return true;
}

static void vc_read_test_end_words_class_and_states(ctest_t *test) {
    CHECK(test, vc_read_end_class_ok());
    for (uint32_t sync = ITEMS_SYNC_ON_POS; sync <= ITEMS_SYNC_NONE; sync++) {
        CHECK(test, sync >= 1u);
    }
    CHECK(test, vc_listed_menu());
    CHECK(test, strstr(vc_read_page_says(VC_COCKTAILS), "\"end_words\":\"2 on sale\"") != NULL);
}

static void vc_read_test_sold_only(ctest_t *test) {
    view_categories_read read;
    rows_data data;
    uint32_t bytes = 0;
    CHECK(test, vc_listed_menu());
    read = vc_read_make(0, 0, 40);
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK(test, rows_data_open(&data, vc_read_place, bytes, &view_categories_page_table));
    CHECK_EQ_U64(test, vc_data_row_count(&data), 5);
    read.sold_only = true;
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes));
    CHECK(test, rows_data_open(&data, vc_read_place, bytes, &view_categories_page_table));
    CHECK_EQ_U64(test, vc_data_row_count(&data), 4);
    CHECK(test, !view_categories_list_before(&read, core_str_from_cstr("15"), &read.before));
    read = vc_read_make(VC_SPECIALS, 0, 1);
    read.sold_only = true;
    CHECK(test, view_categories_list_collect(&read, vc_read_place, sizeof vc_read_place, &bytes) && bytes > 0);
}

CTEST_SUITE("view_categories_read",
            {"sold_only", vc_read_test_sold_only},
            {"end_words_class_and_states", vc_read_test_end_words_class_and_states},
            {"groups_with_nothing_on_sale_stand_last", vc_read_test_groups_with_nothing_on_sale_stand_last},
            {"link_thing", vc_read_test_link_thing},
            {"matches_handler", vc_read_test_matches_handler},
            {"a_name_that_waits_has_a_note", vc_read_test_a_name_that_waits_has_a_note},
            {"an_order_that_waits_has_no_note", vc_read_test_an_order_that_waits_has_no_note},
            {"a_category_the_till_lacks_says_so", vc_read_test_a_category_the_till_lacks_says_so},
            {"group_filter", vc_read_test_group_filter},
            {"pagination", vc_read_test_pagination},
            {"capacity_and_refusals", vc_read_test_capacity_and_refusals})
