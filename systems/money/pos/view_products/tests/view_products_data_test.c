#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"
#include "systems/money/pos/view_products/tests/view_products_data_kit.h"

enum { DATA_TEXT_BUF = 40000, DATA_JSON_BUF = 16384, DATA_ARENA_BUF = 65536, DATA_MASK_BUF = 256, DATA_IDS_CAP = 64 };

typedef struct view_products_data_test_col_spec {
    const char *name;
    const char *label;
    uint8_t key;
    uint8_t kind;
    uint8_t rank;
    uint8_t class;
} view_products_data_test_col_spec;

typedef struct view_products_data_test_pair {
    const char *name;
    const char *value;
} view_products_data_test_pair;

static unsigned char data_reply_buf[VP_DIRECT_BYTES];
static uint32_t data_reply_bytes;
static char data_text_buf[DATA_TEXT_BUF];
static char data_json_buf[DATA_JSON_BUF];
static unsigned char data_arena_buf[DATA_ARENA_BUF];
static char data_mask_buf[DATA_MASK_BUF];
static items_menu data_menu_copy;
static char data_text_ids[DATA_IDS_CAP][32];
static char data_page_ids[DATA_IDS_CAP][32];

static const char data_long_name[] = "ДългоИмеДългоИмеДългоИмеДълг";

static const view_products_data_test_col_spec data_expected_cols[] = {
    {"id", "Number", 1, ROWS_COLUMN_IDENTITY, 3, 1},
    {"open", "Open", 2, ROWS_COLUMN_LINK, 1, 1},
    {"name", "Name", 3, ROWS_COLUMN_WORDS, 1, 1},
    {"price", "Price", 4, ROWS_COLUMN_MONEY, 1, 1},
    {"groups", "Category", 5, ROWS_COLUMN_WORDS, 2, 1},
    {"group_id", "Category number", 6, ROWS_COLUMN_IDENTITY, 3, 1},
    {"sale", "On sale", 7, ROWS_COLUMN_STATE, 1, 1},
    {"sync", "Till", 8, ROWS_COLUMN_STATE, 2, 1},
    {"why", "What the till said", 9, ROWS_COLUMN_WORDS, 3, 1},
};

static core_str_t view_products_data_test_identity_cleaner(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool view_products_data_test_ask(const pos_answered_products *asked, const char *search, uint64_t conn, call_reply *fixed) {
    pos_answered_products copy = *asked;
    ev_head head;
    const unsigned char *payload = NULL;
    copy.call.ticket.conn = conn;
    if (vp_deliver(&copy, (const unsigned char *)search, (uint32_t)strlen(search)) != EVTEST_OK) return false;
    if (evtest_output_count(&vp_kit()->bench) != 1u) return false;
    if (!evtest_output(&vp_kit()->bench, 0, &head, &payload) || head.kind != POS_CALL_REPLY) return false;
    if (head.len > sizeof data_reply_buf || head.len < CALL_REPLY_BYTES) return false;
    memcpy(data_reply_buf, payload, head.len);
    memcpy(fixed, payload, sizeof *fixed);
    data_reply_bytes = head.len;
    return true;
}

static bool view_products_data_test_open_list(const pos_answered_products *asked, const char *search, rows_data *data, call_reply *fixed) {
    if (!view_products_data_test_ask(asked, search, view_products_kit_page_conn, fixed)) return false;
    return view_products_kit_open_payload(&(view_products_kit_bytes){data_reply_buf, data_reply_bytes, 0},
                                          &view_products_list_table, data, fixed);
}

static bool view_products_data_test_open_query(const char *search, uint32_t group, uint8_t retired, rows_data *data) {
    pos_answered_products asked = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    call_reply fixed = {0};
    asked.group = group;
    asked.include_retired = retired;
    return view_products_data_test_open_list(&asked, search, data, &fixed);
}

static core_str_t view_products_data_test_cell(const rows_data *data, rows_place place, const char *name) {
    static char digits[ROWS_DIGITS_BYTES];
    return rows_data_text(data, place, core_str_from_cstr(name), digits);
}

static bool view_products_data_test_cell_eq(const rows_data *data, rows_place place, const char *name, const char *expected) {
    core_str_t value = view_products_data_test_cell(data, place, name);
    if (expected == NULL) return value.ptr == NULL;
    return value.ptr != NULL && core_str_eq(value, core_str_from_cstr(expected));
}

static bool view_products_data_test_row_matches(const rows_data *data, const char *wanted, const view_products_data_test_pair *pairs, size_t count) {
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        if (!view_products_data_test_cell_eq(data, place, "id", wanted)) continue;
        for (size_t index = 0; index < count; index++) {
            if (!view_products_data_test_cell_eq(data, place, pairs[index].name, pairs[index].value)) return false;
        }
        return true;
    }
    return false;
}

static bool view_products_data_test_bytes_hold(const unsigned char *haystack, uint32_t length, const void *needle, size_t needle_len) {
    for (uint32_t offset = 0; offset + needle_len <= length; offset++) {
        if (memcmp(haystack + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

static bool view_products_data_test_col_matches(const rows_field *col, const view_products_data_test_col_spec *spec) {
    if (strcmp(col->name, spec->name) != 0 || strcmp(col->label, spec->label) != 0) return false;
    if (col->shape != 4u || col->key != spec->key || col->kind != spec->kind) return false;
    return col->rank == spec->rank && col->class == spec->class;
}

static void view_products_data_test_table_columns(ctest_t *test) {
    CHECK(test, rows_table_sound(&view_products_list_table));
    CHECK(test, rows_table_told(&view_products_list_table));
    CHECK(test, rows_table_ids(&view_products_list_table, 4));
    CHECK_EQ_U64(test, view_products_list_table.shape, 4);
    CHECK_EQ_U64(test, view_products_list_table.column_count, 9);
    CHECK_EQ_U64(test, view_products_list_table.list_count, 0);
    CHECK_EQ_U64(test, view_products_list_table.left_count, 0);
    for (size_t index = 0; index < 9u; index++) {
        CHECK(test, view_products_data_test_col_matches(&view_products_list_table.columns[index], &data_expected_cols[index]));
    }
}

static void view_products_data_test_full_rows_and_local_id(ctest_t *test) {
    static const view_products_data_test_pair gin[] = {
        {"open", "product:17"}, {"name", "Gin tonic"}, {"price", "6.50"}, {"groups", "Cocktails"}, {"group_id", "5"},
        {"sale", "on sale"}, {"sync", "in the till"}, {"why", NULL}};
    static const view_products_data_test_pair tonic[] = {
        {"open", "product:new-8"}, {"name", "Тоник"}, {"price", "3.20"}, {"groups", "Soft drinks"}, {"group_id", "9"},
        {"sale", "on sale"}, {"sync", "not in the till yet"}, {"why", NULL}};
    rows_data data;
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_item(62, 100, VP_SPECIALS, ""));
    CHECK(test, view_products_data_test_open_query("", 0, 0, &data));
    CHECK(test, view_products_data_test_row_matches(&data, "17", gin, 8));
    CHECK(test, view_products_data_test_row_matches(&data, "new-8", tonic, 8));
    CHECK(test, view_products_data_test_row_matches(&data, "62", &(view_products_data_test_pair){"name", "(no name)"}, 1));
}

static bool view_products_data_test_seed_states(void) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    vp_change_spec tonic = {.change = 3, .rev = 1, .key = 10, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL,
                            .price_cents = 320, .group = VP_SOFT, .name = "Тоник"};
    deleted.status = POS_STATUS_DELETED;
    if (!vp_menu() || !vp_put(&deleted, "Old") || !vp_item(80, 350, VP_SPECIALS, "Gone")) return false;
    if (!vp_pull_complete(75, 1) || !vp_update(1, 22, POS_FIELD_PRICE, 220)) return false;
    if (!vp_failed(1, 1, "Item locked") || !vp_update(2, 23, POS_FIELD_PRICE, 290)) return false;
    if (!vp_failed(2, 1, "") || !vp_change(&tonic)) return false;
    return vp_held(3, "ZQ-WAIT-REASON");
}

static void view_products_data_test_sale_and_sync_states(ctest_t *test) {
    static const struct { const char *item_id; const char *col; const char *val; } checks[] = {
        {"31", "sale", "not on sale now"}, {"31", "sync", "in the till"}, {"70", "sale", "deleted at the till"},
        {"70", "sync", NULL}, {"70", "why", NULL}, {"80", "sale", "gone from the till"}, {"80", "sync", NULL},
        {"22", "sync", "refused by the till"}, {"22", "why", "Item locked"}, {"23", "sync", "refused by the till"},
        {"23", "why", "no reason given"}, {"new-10", "sync", "not in the till yet"}, {"new-10", "why", NULL}};
    rows_data data;
    CHECK(test, view_products_data_test_seed_states());
    CHECK(test, view_products_data_test_open_query("", 0, 1, &data));
    for (size_t index = 0; index < sizeof checks / sizeof checks[0]; index++) {
        view_products_data_test_pair pair = {checks[index].col, checks[index].val};
        CHECK(test, view_products_data_test_row_matches(&data, checks[index].item_id, &pair, 1));
    }
}

static bool view_products_data_test_groups_eq(const rows_data *data, const char *wanted, const char *groups, const char *group_id) {
    view_products_data_test_pair pairs[2] = {{"groups", groups}, {"group_id", group_id}};
    return view_products_data_test_row_matches(data, wanted, pairs, 2);
}

static void view_products_data_test_categories_and_clamp(ctest_t *test) {
    pos_put_item two_cats = vp_put_of(63, 100, VP_COCKTAILS);
    pos_put_item four_cats = vp_put_of(64, 100, VP_COCKTAILS);
    rows_data data;
    two_cats.groups[1] = VP_SOFT;
    two_cats.n_groups = 2;
    four_cats.groups[1] = VP_HOT;
    four_cats.groups[2] = VP_SOFT;
    four_cats.groups[3] = VP_SPECIALS;
    four_cats.n_groups = 4;
    CHECK(test, vp_menu() && vp_item(61, 100, 0, "Loose") && vp_put(&two_cats, "Two") && vp_put(&four_cats, "Four"));
    CHECK(test, view_products_data_test_open_query("", 0, 0, &data));
    CHECK(test, view_products_data_test_groups_eq(&data, "61", "no category", NULL));
    CHECK(test, view_products_data_test_groups_eq(&data, "17", "Cocktails", "5"));
    CHECK(test, view_products_data_test_groups_eq(&data, "63", "Cocktails, Soft drinks", "5"));
    CHECK(test, view_products_data_test_groups_eq(&data, "64", "Cocktails, Hot drinks, Soft drinks, Specials", "5"));
}

static void view_products_data_test_over_four_and_longest_groups(ctest_t *test) {
    static const char joined[] =
        "АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЬ, абвгдежзийклмнопрстуфхцчшщъь, "
        "КАТЕГОРИЯПЪРВАДВЕЧЕТИРИПЕТОК, категориявторатричетирипетът";
    pos_put_item full = vp_put_of(65, 100, 101);
    rows_data data;
    full.groups[1] = 102;
    full.groups[2] = 103;
    full.groups[3] = 104;
    full.n_groups = 4;
    CHECK(test, vp_reset() && vp_group(101, "АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЬ"));
    CHECK(test, vp_group(102, "абвгдежзийклмнопрстуфхцчшщъь"));
    CHECK(test, vp_group(103, "КАТЕГОРИЯПЪРВАДВЕЧЕТИРИПЕТОК"));
    CHECK(test, vp_group(104, "категориявторатричетирипетът") && vp_put(&full, "LongCats"));
    memcpy(&data_menu_copy, vp_image(), sizeof data_menu_copy);
    data_menu_copy.items[0].n_groups = 7;
    CHECK(test, evtest_kit_preset(vp_kit(), "pos.menu", &data_menu_copy, sizeof data_menu_copy) == EVTEST_OK);
    CHECK_EQ_U64(test, strlen(joined), 230);
    CHECK(test, view_products_data_test_open_query("", 0, 0, &data));
    CHECK(test, view_products_data_test_groups_eq(&data, "65", joined, "101"));
}

static bool view_products_data_test_seed_missing_cats(void) {
    vp_change_spec spec = {.change = 2, .rev = 1, .key = 10, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL,
                           .price_cents = 100, .group = POS_GROUP_LOCAL + 1u, .name = "LocalNamed"};
    if (!vp_menu() || !vp_group(77, "") || !vp_item(60, 100, 77, "UnnamedCat")) return false;
    if (!vp_item(61, 100, 88, "AbsentCat") || !vp_local_category(1, 1, "Лятно меню") || !vp_change(&spec)) return false;
    spec.change = 3;
    spec.key = 11;
    spec.group = POS_GROUP_LOCAL + 2u;
    spec.name = "LocalAbsent";
    return vp_change(&spec);
}

static bool view_products_data_test_group_lifecycle(const char *group_name, bool drop_first) {
    pos_group_id drop = {.group = 88};
    rows_data data;
    if (drop_first ? !vp_fold(POS_GROUP_DROPPED, &drop, sizeof drop) : !vp_group(88, group_name)) return false;
    if (!view_products_data_test_open_query("AbsentCat", 0, 0, &data)) return false;
    return view_products_data_test_groups_eq(&data, "61", drop_first ? "group 88" : group_name, "88");
}

static void view_products_data_test_missing_and_local_categories(ctest_t *test) {
    static const struct { const char *item_id; const char *groups; const char *group_id; } rows[] = {
        {"60", "group 77", "77"}, {"61", "group 88", "88"},
        {"new-10", "Лятно меню", "new-1"}, {"new-11", "group new-2", "new-2"}};
    rows_data data;
    CHECK(test, view_products_data_test_seed_missing_cats());
    CHECK(test, view_products_data_test_open_query("", 0, 0, &data));
    for (size_t index = 0; index < 4u; index++) {
        CHECK(test, view_products_data_test_groups_eq(&data, rows[index].item_id, rows[index].groups, rows[index].group_id));
    }
    CHECK(test, view_products_data_test_group_lifecycle("Seasonal", false));
    CHECK(test, view_products_data_test_group_lifecycle("Seasonal", true));
}

static void view_products_data_test_prices(ctest_t *test) {
    rows_data data;
    CHECK(test, vp_reset() && vp_group(VP_SOFT, "Soft"));
    CHECK(test, vp_item(1, 0, VP_SOFT, "Zero") && vp_item(2, -120, VP_SOFT, "Neg"));
    CHECK(test, vp_item(3, 2147483647, VP_SOFT, "Largest") && view_products_data_test_open_query("", 0, 0, &data));
    CHECK(test, view_products_data_test_row_matches(&data, "1", &(view_products_data_test_pair){"price", "0.00"}, 1));
    CHECK(test, view_products_data_test_row_matches(&data, "2", &(view_products_data_test_pair){"price", "-1.20"}, 1));
    CHECK(test, view_products_data_test_row_matches(&data, "3", &(view_products_data_test_pair){"price", "21474836.47"}, 1));
}

static void view_products_data_test_expect_count(ctest_t *test, uint32_t offset, uint32_t rows, uint64_t rest) {
    pos_answered_products asked = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    call_reply fixed = {0};
    rows_data data;
    asked.offset = offset;
    CHECK(test, view_products_data_test_open_list(&asked, "", &data, &fixed));
    CHECK_EQ_U64(test, view_products_kit_row_count(&data), rows);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, 4), rest);
}

static void view_products_data_test_counts_and_offsets(ctest_t *test) {
    pos_answered_products asked = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, vp_reset() && view_products_data_test_open_list(&asked, "", &data, &fixed));
    CHECK_EQ_U64(test, fixed.bytes, 0);
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_U64(test, view_products_kit_row_count(&data), 0);
    CHECK(test, vp_many_products(1));
    view_products_data_test_expect_count(test, 0, 1, 0);
    CHECK(test, vp_many_products(40));
    view_products_data_test_expect_count(test, 0, 40, 0);
    CHECK(test, vp_many_products(41));
    view_products_data_test_expect_count(test, 0, 40, 1);
    view_products_data_test_expect_count(test, 41, 0, 0);
    view_products_data_test_expect_count(test, 42, 0, 0);
    view_products_data_test_expect_count(test, UINT32_MAX, 0, 0);
}

static void view_products_data_test_five_twelve(ctest_t *test) {
    CHECK(test, vp_many_products(512));
    view_products_data_test_expect_count(test, 0, 40, 472);
    view_products_data_test_expect_count(test, 480, 32, 0);
}

static uint32_t view_products_data_test_parse_text_ids(const char *text, uint32_t length) {
    const char *cursor = memchr(text, '\n', length);
    const char *end = text + length;
    uint32_t count = 0;
    while (cursor != NULL && cursor + 1 < end && count < DATA_IDS_CAP) {
        const char *line = cursor + 1;
        const char *bar = strstr(line, " | ");
        size_t id_len = bar != NULL ? (size_t)(bar - line) : 0u;
        if (id_len == 0u || id_len >= sizeof data_text_ids[0]) break;
        memcpy(data_text_ids[count], line, id_len);
        data_text_ids[count][id_len] = '\0';
        count++;
        cursor = memchr(line, '\n', (size_t)(end - line));
    }
    return count;
}

static uint32_t view_products_data_test_read_page_ids(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place) && count < DATA_IDS_CAP) {
        core_str_t value = view_products_data_test_cell(data, place, "id");
        if (value.len == 0u || value.len >= sizeof data_page_ids[0]) return DATA_IDS_CAP + 1u;
        memcpy(data_page_ids[count], value.ptr, value.len);
        data_page_ids[count][value.len] = '\0';
        count++;
    }
    return count;
}

static bool view_products_data_test_same_ids(const char *search, uint32_t group, uint8_t retired) {
    pos_answered_products asked = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    call_reply fixed = {0};
    core_buf_t buffer;
    rows_data data;
    asked.group = group;
    asked.include_retired = retired;
    if (!view_products_data_test_ask(&asked, search, view_products_kit_text_conn, &fixed)) return false;
    if (!core_buf_init(&buffer, data_text_buf, sizeof data_text_buf)) return false;
    if (rows_render(data_reply_buf + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    if (!view_products_data_test_open_list(&asked, search, &data, &fixed)) return false;
    uint32_t text_count = view_products_data_test_parse_text_ids(core_buf_cstr(&buffer), (uint32_t)core_buf_len(&buffer));
    if (text_count != view_products_data_test_read_page_ids(&data)) return false;
    for (uint32_t index = 0; index < text_count; index++) {
        if (strcmp(data_text_ids[index], data_page_ids[index]) != 0) return false;
    }
    return true;
}

static void view_products_data_test_filters_match_text(ctest_t *test) {
    static const struct { const char *search; uint32_t group; uint8_t retired; } queries[] = {
        {"", 0, 0}, {"", 0, 1}, {"", VP_SOFT, 0}, {"", VP_SOFT, 1},
        {"", VP_SPECIALS, 1}, {"gin", 0, 0}, {"ЛИМОН", 0, 1}};
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    CHECK(test, vp_put(&deleted, "Old"));
    CHECK(test, vp_item(80, 350, VP_SPECIALS, "Gone"));
    CHECK(test, vp_pull_complete(75, 1));
    for (size_t index = 0; index < 7u; index++) {
        CHECK(test, view_products_data_test_same_ids(queries[index].search, queries[index].group, queries[index].retired));
    }
}

static bool view_products_data_test_write_json(const rows_data *data, const json_value_t **root) {
    core_buf_t buffer;
    json_writer_t writer;
    core_arena_t arena;
    rows_words words = {.place = data_mask_buf, .capacity = sizeof data_mask_buf,
                        .shown = view_products_data_test_identity_cleaner, .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    if (!core_buf_init(&buffer, data_json_buf, sizeof data_json_buf)) return false;
    if (!json_w_init(&writer, &buffer)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(data, &place)) {
        if (!rows_data_write(data, place, &words, &writer)) return false;
    }
    json_w_end_array(&writer);
    if (!json_w_done(&writer)) return false;
    core_arena_init(&arena, data_arena_buf, sizeof data_arena_buf);
    return json_parse(&arena, core_buf_str(&buffer), NULL, root, NULL) == JSON_OK;
}

static bool view_products_data_test_json_name_eq(const json_value_t *array, size_t index, const char *expected) {
    core_str_t value = {0};
    const json_value_t *name = json_obj_get(json_at(array, index), core_str_from_cstr("name"));
    return json_get_str(name, &value) && core_str_eq(value, core_str_from_cstr(expected));
}

static bool view_products_data_test_seed_hostile(void) {
    if (!vp_reset() || !vp_group(VP_SOFT, "Soft")) return false;
    if (!vp_item(1, 100, VP_SOFT, "1-Before") || !vp_item(2, 100, VP_SOFT, "2-Ctrl\x01\t\n\x7F" "End")) return false;
    if (!vp_item(3, 100, VP_SOFT, "3-Placeholder") || !vp_item(4, 100, VP_SOFT, data_long_name)) return false;
    if (!vp_item(5, 100, VP_SOFT, "5-Q\"S\\B{\nL") || !vp_item(6, 100, VP_SOFT, "6-After")) return false;
    memcpy(&data_menu_copy, vp_image(), sizeof data_menu_copy);
    vp_copy(data_menu_copy.items[2].name, sizeof data_menu_copy.items[2].name, "3-Bad\xFFName");
    return evtest_kit_preset(vp_kit(), "pos.menu", &data_menu_copy, sizeof data_menu_copy) == EVTEST_OK;
}

static void view_products_data_test_hostile_text_and_json(ctest_t *test) {
    static const char *const names[] = {"1-Before", "2-Ctrl    End", "?", "5-Q\"S\\B{ L", "6-After", data_long_name};
    rows_data data;
    const json_value_t *root = NULL;
    CHECK(test, view_products_data_test_seed_hostile());
    CHECK_EQ_U64(test, strlen(data_long_name), 56);
    CHECK(test, view_products_data_test_open_query("", 0, 0, &data));
    CHECK_EQ_U64(test, view_products_kit_row_count(&data), 6);
    CHECK(test, view_products_data_test_write_json(&data, &root));
    CHECK_EQ_U64(test, json_len(root), 6);
    for (size_t index = 0; index < 6u; index++) {
        CHECK(test, view_products_data_test_json_name_eq(root, index, names[index]));
    }
}

static bool view_products_data_test_no_marks(const unsigned char *tail, uint32_t bytes) {
    static const char *const marks[] = {"ZQ-INV-MARK", "ZQ-HELD-MARK", "shortened", "987654321", "876543210", "765432109"};
    static const uint32_t nums[] = {987654321u, 876543210u, 765432109u};
    for (size_t index = 0; index < 6u; index++) {
        if (view_products_data_test_bytes_hold(tail, bytes, marks[index], strlen(marks[index]))) return false;
    }
    for (size_t index = 0; index < 3u; index++) {
        if (view_products_data_test_bytes_hold(tail, bytes, &nums[index], 4)) return false;
    }
    return true;
}

static bool view_products_data_test_seed_marked(void) {
    pos_put_item marked = vp_put_of(17, 650, VP_COCKTAILS);
    marked.tax_group = 987654321u;
    marked.unit = 876543210u;
    marked.flags = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT;
    vp_copy(marked.inv, sizeof marked.inv, "ZQ-INV-MARK");
    if (!vp_reset() || !vp_group(VP_COCKTAILS, "Cocktails") || !vp_put(&marked, "Plain gin")) return false;
    if (!vp_update(1, 17, POS_FIELD_PRICE, 660) || !vp_held(1, "ZQ-HELD-MARK")) return false;
    memcpy(&data_menu_copy, vp_image(), sizeof data_menu_copy);
    data_menu_copy.items[0].flags |= POS_FLAG_NAME_CUT;
    data_menu_copy.changes[0].change = 765432109u;
    return evtest_kit_preset(vp_kit(), "pos.menu", &data_menu_copy, sizeof data_menu_copy) == EVTEST_OK;
}

static void view_products_data_test_holds_nothing_else(ctest_t *test) {
    pos_answered_products asked = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    call_reply fixed = {0};
    rows_data data;
    core_buf_t buffer;
    CHECK(test, view_products_data_test_seed_marked());
    CHECK(test, view_products_data_test_ask(&asked, "", view_products_kit_text_conn, &fixed));
    CHECK(test, core_buf_init(&buffer, data_text_buf, sizeof data_text_buf));
    CHECK(test, rows_render(data_reply_buf + CALL_REPLY_BYTES, fixed.bytes, &buffer) == ROWS_RENDERED);
    CHECK(test, strstr(core_buf_cstr(&buffer), "name shortened") != NULL);
    CHECK(test, view_products_data_test_open_list(&asked, "", &data, &fixed));
    CHECK(test, view_products_data_test_no_marks(data_reply_buf + CALL_REPLY_BYTES, fixed.bytes));
}

static void view_products_data_test_check_error(ctest_t *test, uint8_t outcome, const char *text) {
    pos_answered_products asked = vp_answered(POS_TOOL_LIST_PRODUCTS, outcome);
    call_reply fixed = {0};
    CHECK(test, view_products_data_test_ask(&asked, text, view_products_kit_page_conn, &fixed));
    CHECK_EQ_U64(test, fixed.bytes, 0);
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK(test, rows_look_why(&fixed) == NULL);
}

static void view_products_data_test_check_not_yet(ctest_t *test, uint16_t tool, uint32_t key) {
    pos_answered_products asked = vp_answered(tool, tool == POS_TOOL_ADD_PRODUCT ? POS_OUTCOME_CHANGED : POS_OUTCOME_READ);
    call_reply fixed = {0};
    asked.key = key;
    CHECK(test, view_products_data_test_ask(&asked, "", view_products_kit_page_conn, &fixed));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, rows_look_why(&fixed), "not on a page yet");
}

static void view_products_data_test_errors_and_other_reads(ctest_t *test) {
    CHECK(test, vp_menu());
    view_products_data_test_check_error(test, POS_OUTCOME_BAD_ARGUMENTS, "bad args");
    view_products_data_test_check_error(test, POS_OUTCOME_BROKEN, "broken");
    view_products_data_test_check_not_yet(test, POS_TOOL_GET_PRODUCT_CHANGE, 0);
    view_products_data_test_check_not_yet(test, POS_TOOL_GET_PRODUCT_CHANGE, vp_key_of(17));
    view_products_data_test_check_not_yet(test, POS_TOOL_ADD_PRODUCT, vp_key_of(17));
}

CTEST_SUITE("view_products_data", {"table_columns", view_products_data_test_table_columns},
            {"full_rows_and_local_id", view_products_data_test_full_rows_and_local_id},
            {"sale_and_sync_states", view_products_data_test_sale_and_sync_states},
            {"categories_and_clamp", view_products_data_test_categories_and_clamp},
            {"over_four_and_longest_groups", view_products_data_test_over_four_and_longest_groups},
            {"missing_and_local_categories", view_products_data_test_missing_and_local_categories},
            {"prices", view_products_data_test_prices}, {"counts_and_offsets", view_products_data_test_counts_and_offsets},
            {"five_twelve", view_products_data_test_five_twelve}, {"filters_match_text", view_products_data_test_filters_match_text},
            {"hostile_text_and_json", view_products_data_test_hostile_text_and_json},
            {"holds_nothing_else", view_products_data_test_holds_nothing_else},
            {"errors_and_other_reads", view_products_data_test_errors_and_other_reads})
