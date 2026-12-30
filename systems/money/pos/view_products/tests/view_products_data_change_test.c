#include <limits.h>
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

enum { DC_TEXT_BUF = 40000, DC_JSON_BUF = 16384, DC_ARENA_BUF = 65536, DC_MASK_BUF = 300, DC_IDS_CAP = 64, DC_GUARD = 0xA5 };

typedef struct dc_col_spec {
    const char *const *names;
    const char *const *labels;
    const uint8_t *keys;
    const uint8_t *kinds;
    const uint8_t *ranks;
    const uint8_t *words_of;
    size_t count;
} dc_col_spec;

typedef struct dc_state_case {
    uint32_t pos_id;
    uint32_t reserved;
    const char *want_id;
    const char *want_sync;
    const char *want_why;
} dc_state_case;

static unsigned char dc_reply_buf[VP_DIRECT_BYTES];
static uint32_t dc_reply_bytes;
static char dc_text_buf[DC_TEXT_BUF];
static char dc_json_buf[DC_JSON_BUF];
static unsigned char dc_arena_buf[DC_ARENA_BUF];
static char dc_mask_buf[DC_MASK_BUF];
static char dc_cut_buf[260];
static items_menu dc_menu_copy;
static char dc_text_ids[DC_IDS_CAP][32];
static char dc_page_ids[DC_IDS_CAP][32];
static const char dc_cyr_name[] = "ДългоИмеДългоИмеДългоИмеДълг";
static const char dc_cyr_cat[] = "ДългаГрупаДългаГрупаДългаГру";

static const char *const dc_chg_names[] = {"id", "open", "name", "kind", "asked", "sync", "sync_words", "why"};
static const char *const dc_chg_labels[] = {"Number", "Open", "Name", "What", "Asked for", "Till", "Till", "What the till said"};
static const uint8_t dc_chg_keys[] = {1, 2, 3, 4, 5, 6, 8, 7};
static const uint8_t dc_chg_kinds[] = {ROWS_COLUMN_IDENTITY, ROWS_COLUMN_LINK, ROWS_COLUMN_WORDS, ROWS_COLUMN_WORDS,
                                       ROWS_COLUMN_WORDS, ROWS_COLUMN_STATE, ROWS_COLUMN_WORDS, ROWS_COLUMN_WORDS};
static const uint8_t dc_chg_ranks[] = {3, 1, 1, 1, 1, 1, 1, 2};
static const uint8_t dc_chg_words_of[] = {0, 0, 0, 0, 0, 0, 6, 0};
static const char *const dc_one_names[] = {
    "id", "open", "name", "price", "groups", "group_id", "sale", "sale_words", "sync", "sync_words", "why", "asked"};
static const char *const dc_one_labels[] = {
    "Number", "Open", "Name", "Price", "Category", "Category number", "On sale", "On sale", "Till", "Till",
    "What the till said", "Asked for"};
static const uint8_t dc_one_keys[] = {1, 2, 3, 4, 5, 6, 7, 11, 8, 12, 9, 10};
static const uint8_t dc_one_kinds[] = {
    ROWS_COLUMN_IDENTITY, ROWS_COLUMN_LINK, ROWS_COLUMN_WORDS, ROWS_COLUMN_MONEY, ROWS_COLUMN_WORDS, ROWS_COLUMN_IDENTITY,
    ROWS_COLUMN_STATE, ROWS_COLUMN_WORDS, ROWS_COLUMN_STATE, ROWS_COLUMN_WORDS, ROWS_COLUMN_WORDS, ROWS_COLUMN_WORDS};
static const uint8_t dc_one_ranks[] = {3, 1, 1, 1, 2, 3, 1, 1, 2, 2, 3, 1};
static const uint8_t dc_one_words_of[] = {0, 0, 0, 0, 0, 0, 0, 7, 0, 8, 0, 0};

static core_str_t dc_identity_cleaner(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool dc_ask(uint32_t key, uint32_t offset, uint64_t conn, call_reply *fixed) {
    pos_answered_products asked = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    ev_head head;
    const unsigned char *payload = NULL;
    asked.key = key;
    asked.offset = offset;
    asked.call.ticket.conn = conn;
    if (vp_deliver(&asked, (const unsigned char *)"", 0u) != EVTEST_OK) return false;
    if (evtest_output_count(&vp_kit()->bench) != 1u) return false;
    if (!evtest_output(&vp_kit()->bench, 0, &head, &payload) || head.kind != POS_CALL_REPLY) return false;
    if (head.len > sizeof dc_reply_buf || head.len < CALL_REPLY_BYTES) return false;
    memcpy(dc_reply_buf, payload, head.len);
    memcpy(fixed, payload, sizeof *fixed);
    dc_reply_bytes = head.len;
    return true;
}

static bool dc_open(uint32_t key, uint32_t offset, rows_data *data, call_reply *fixed) {
    const rows_table *table = key == 0u ? &view_products_changes_table : &view_products_one_table;
    view_products_kit_bytes raw;
    if (!dc_ask(key, offset, view_products_kit_page_conn, fixed)) return false;
    raw = (view_products_kit_bytes){dc_reply_buf, dc_reply_bytes, 0};
    return view_products_kit_open_payload(&raw, table, data, fixed);
}

static bool dc_open_has(uint32_t key, const char *wanted, const char *name, const char *expected) {
    call_reply fixed = {0};
    rows_data data;
    return dc_open(key, 0, &data, &fixed) && view_products_kit_field_eq(&data, wanted, name, expected);
}

static void dc_check_col(ctest_t *test, const rows_table *table, const dc_col_spec *spec, size_t index) {
    const rows_field *col = &table->columns[index];
    CHECK(test, strcmp(col->name, spec->names[index]) == 0);
    CHECK(test, strcmp(col->label, spec->labels[index]) == 0);
    CHECK_EQ_U64(test, col->shape, table->shape);
    CHECK_EQ_U64(test, col->key, spec->keys[index]);
    CHECK_EQ_U64(test, col->kind, spec->kinds[index]);
    CHECK_EQ_U64(test, col->rank, spec->ranks[index]);
    CHECK_EQ_U64(test, col->class, 1);
    CHECK_EQ_U64(test, col->words_of, spec->words_of[index]);
}

static void dc_check_table(ctest_t *test, const rows_table *table, uint16_t shape, const dc_col_spec *spec) {
    CHECK(test, rows_table_sound(table));
    CHECK(test, rows_table_told(table));
    CHECK(test, rows_table_ids(table, shape));
    CHECK_EQ_U64(test, table->shape, shape);
    CHECK_EQ_U64(test, table->column_count, spec->count);
    CHECK_EQ_U64(test, table->list_count, 0);
    CHECK_EQ_U64(test, table->left_count, 0);
    for (size_t index = 0; index < spec->count; index++) dc_check_col(test, table, spec, index);
}

static void dc_test_tables_and_columns(ctest_t *test) {
    dc_col_spec chg = {dc_chg_names, dc_chg_labels, dc_chg_keys, dc_chg_kinds, dc_chg_ranks, dc_chg_words_of, 8};
    dc_col_spec one = {dc_one_names, dc_one_labels, dc_one_keys, dc_one_kinds, dc_one_ranks, dc_one_words_of, 12};
    dc_check_table(test, &view_products_changes_table, 5, &chg);
    dc_check_table(test, &view_products_one_table, 6, &one);
}

static void dc_test_full_change_and_one_rows(ctest_t *test) {
    static const view_products_kit_pair change_row[] = {
        {"open", "product:new-8"}, {"name", "Тоник"}, {"kind", "new product"},
        {"asked", "name Тоник, category Soft drinks, price 3.20"}, {"sync", "not_yet"}, {"why", NULL}};
    static const view_products_kit_pair one_row[] = {
        {"open", "product:new-8"}, {"name", "Тоник"}, {"price", "3.20"}, {"groups", "Soft drinks"},
        {"group_id", "9"}, {"sale", "on_sale"}, {"sync", "not_yet"}, {"why", NULL},
        {"asked", "name Тоник, category Soft drinks, price 3.20"}};
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    CHECK(test, dc_open(0, 0, &data, &fixed));
    CHECK_EQ_U64(test, view_products_kit_row_count(&data), 1);
    CHECK(test, view_products_kit_row_matches(&data, "new-8", change_row, 6));
    CHECK(test, dc_open(8, 0, &data, &fixed));
    CHECK_EQ_U64(test, view_products_kit_row_count(&data), 1);
    CHECK(test, view_products_kit_row_matches(&data, "new-8", one_row, 9));
}

static bool dc_seed_cat_states(void) {
    vp_change_spec wait_cat = {.change = 4, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                               .group = POS_GROUP_LOCAL + 1u, .key = vp_key_of(23)};
    vp_change_spec bad_cat = {.change = 5, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                              .group = POS_GROUP_LOCAL + 2u, .key = vp_key_of(30)};
    vp_change_spec empty_cat = {.change = 6, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                                .group = POS_GROUP_LOCAL + 3u, .key = vp_key_of(40)};
    return vp_change(&wait_cat) && vp_change(&bad_cat) && vp_change(&empty_cat);
}

static bool dc_seed_item_states(void) {
    if (!vp_update(1, 17, POS_FIELD_PRICE, 660) || !vp_failed(1, 1, "Item locked")) return false;
    if (!vp_update(2, 18, POS_FIELD_PRICE, 710) || !vp_failed(2, 1, "")) return false;
    return vp_update(3, 22, POS_FIELD_PRICE, 210) && vp_held(3, "ZQ-HELD-REASON");
}

static bool dc_seed_all_states(void) {
    if (!vp_menu() || !vp_local_category(1, 1, "WaitCat") || !vp_local_category(2, 2, "RefCat")) return false;
    if (!vp_category_failed(2, "Group denied") || !vp_local_category(3, 3, "EmptyRef")) return false;
    return vp_category_failed(3, "") && dc_seed_item_states() && dc_seed_cat_states();
}

static void dc_check_state(ctest_t *test, const dc_state_case *spec) {
    view_products_kit_pair pairs[2] = {{"sync", spec->want_sync}, {"why", spec->want_why}};
    uint32_t key = vp_key_of(spec->pos_id);
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, dc_open(0, 0, &data, &fixed));
    CHECK(test, view_products_kit_row_matches(&data, spec->want_id, pairs, 2));
    CHECK(test, !view_products_kit_bytes_hold(dc_reply_buf, dc_reply_bytes, "ZQ-HELD-REASON", 14));
    CHECK(test, dc_open(key, 0, &data, &fixed));
    CHECK(test, view_products_kit_row_matches(&data, spec->want_id, pairs, 2));
    CHECK(test, !view_products_kit_bytes_hold(dc_reply_buf, dc_reply_bytes, "ZQ-HELD-REASON", 14));
}

static void dc_test_states_in_both_reads(ctest_t *test) {
    static const dc_state_case cases[] = {
        {17, 0, "17", "refused", "Item locked"}, {18, 0, "18", "refused", "no reason given"},
        {22, 0, "22", "not_yet", NULL}, {23, 0, "23", "waits_for_category", NULL},
        {30, 0, "30", "category_refused", "Group denied"},
        {40, 0, "40", "category_refused", "no reason given"},
    };
    CHECK(test, dc_seed_all_states());
    for (size_t index = 0; index < 6u; index++) dc_check_state(test, &cases[index]);
}

static bool dc_seed_category_lifecycle(void) {
    vp_change_spec move = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                           .group = POS_GROUP_LOCAL + 1u};
    if (!vp_menu() || !vp_local_category(1, 1, "Лятно")) return false;
    move.key = vp_key_of(17);
    return vp_change(&move) && vp_category_failed(1, "Denied");
}

static void dc_test_category_lifecycle(ctest_t *test) {
    pos_group_id drop = {.group = POS_GROUP_LOCAL + 1u};
    pos_category_applied applied = {.change = 1, .rev = 1, .group = POS_GROUP_LOCAL + 1u, .pos_group = 99,
                                    .outcome = POS_APPLIED_DONE};
    uint32_t key;
    CHECK(test, dc_seed_category_lifecycle());
    key = vp_key_of(17);
    CHECK(test, dc_open_has(key, "17", "sync", "category_refused"));
    CHECK(test, vp_fold(POS_CATEGORY_DROPPED, &drop, sizeof drop));
    CHECK(test, dc_open_has(key, "17", "sync", "waits_for_category"));
    CHECK(test, dc_open_has(key, "17", "why", NULL));
    CHECK(test, vp_local_category(1, 1, "Лятно"));
    CHECK(test, vp_fold(POS_CATEGORY_APPLIED, &applied, sizeof applied));
    CHECK(test, dc_open_has(key, "17", "sync", "not_yet"));
    CHECK(test, dc_open_has(key, "17", "why", NULL));
}

static bool dc_seed_kinds(void) {
    vp_change_spec mixed = {.change = 4, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE | POS_FIELD_SALES,
                            .price_cents = 500, .forbid = 1};
    vp_change_spec none = {.change = 5, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = 0};
    vp_change_spec rename = {.change = 6, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_NAME, .name = "Gin XL"};
    if (!vp_menu() || !vp_add_tonic(0) || !vp_retire(2, 17, 1) || !vp_retire(3, 31, 0)) return false;
    mixed.key = vp_key_of(18);
    none.key = vp_key_of(22);
    rename.key = vp_key_of(23);
    return vp_change(&mixed) && vp_change(&none) && vp_change(&rename);
}

static void dc_test_kinds_and_empty_asked(ctest_t *test) {
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, dc_seed_kinds());
    CHECK(test, dc_open(0, 0, &data, &fixed));
    CHECK(test, view_products_kit_field_eq(&data, "new-8", "kind", "new product"));
    CHECK(test, view_products_kit_field_eq(&data, "17", "kind", "take off sale"));
    CHECK(test, view_products_kit_field_eq(&data, "31", "kind", "put back on sale"));
    CHECK(test, view_products_kit_field_eq(&data, "18", "kind", "change"));
    CHECK(test, view_products_kit_field_eq(&data, "22", "kind", "change"));
    CHECK(test, view_products_kit_field_eq(&data, "22", "asked", NULL));
    CHECK(test, view_products_kit_field_eq(&data, "23", "kind", "change"));
}

static bool dc_asked_eq(const items_change_info *change, const char *expected) {
    char storage[257];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return false;
    size_t length = view_products_asked_words(vp_image(), change, &buffer);
    return length == strlen(expected) && strcmp(core_buf_cstr(&buffer), expected) == 0;
}

static void dc_test_asked_fields_and_prices(ctest_t *test) {
    static const struct { uint8_t kind; uint8_t mask; uint8_t forbid; int32_t cents; uint32_t group;
                          const char *name; const char *want; } cases[] = {
        {POS_CHANGE_UPDATE, POS_FIELD_NAME, 0, 0, 0, "Gin XL", "name Gin XL"},
        {POS_CHANGE_UPDATE, POS_FIELD_GROUP, 0, 0, VP_COCKTAILS, NULL, "category Cocktails"},
        {POS_CHANGE_UPDATE, POS_FIELD_GROUP, 0, 0, 77, NULL, "category group 77"},
        {POS_CHANGE_UPDATE, POS_FIELD_GROUP, 0, 0, POS_GROUP_LOCAL + 1u, NULL, "category group new-1"},
        {POS_CHANGE_UPDATE, POS_FIELD_PRICE, 0, 0, 0, NULL, "price 0.00"},
        {POS_CHANGE_UPDATE, POS_FIELD_PRICE, 0, -5, 0, NULL, "price -0.05"},
        {POS_CHANGE_UPDATE, POS_FIELD_PRICE, 0, 100000, 0, NULL, "price 1000.00"},
        {POS_CHANGE_UPDATE, POS_FIELD_PRICE, 0, INT32_MIN, 0, NULL, "price -21474836.48"},
        {POS_CHANGE_UPDATE, POS_FIELD_PRICE, 0, INT32_MAX, 0, NULL, "price 21474836.47"},
        {POS_CHANGE_UPDATE, POS_FIELD_SALES, 1, 0, 0, NULL, "off sale"},
        {POS_CHANGE_UPDATE, POS_FIELD_SALES, 0, 0, 0, NULL, "back on sale"},
        {POS_CHANGE_UPDATE, POS_FIELDS_ALL, 0, 650, VP_HOT, "Gin XL",
         "name Gin XL, category Hot drinks, price 6.50, back on sale"},
        {POS_CHANGE_ADD, POS_FIELDS_ALL, 0, 650, VP_HOT, "Gin XL", "name Gin XL, category Hot drinks, price 6.50"},
        {POS_CHANGE_ADD, POS_FIELDS_ALL, 1, 650, VP_HOT, "Gin XL", "name Gin XL, category Hot drinks, price 6.50, off sale"},
    };
    CHECK(test, vp_menu());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        items_change_info change = {.kind = cases[index].kind, .mask = cases[index].mask, .forbid = cases[index].forbid,
                                    .price_cents = cases[index].cents, .group = cases[index].group, .tax_group = 99,
                                    .unit = 88, .inv = core_str_from_cstr("INV-9")};
        if (cases[index].name != NULL) change.name = core_str_from_cstr(cases[index].name);
        CHECK(test, dc_asked_eq(&change, cases[index].want));
    }
}

static void dc_check_cut(ctest_t *test, const items_change_info *change, size_t cap) {
    core_buf_t buffer;
    size_t written;
    memset(dc_cut_buf, DC_GUARD, sizeof dc_cut_buf);
    CHECK(test, core_buf_init(&buffer, cap == 0u ? NULL : dc_cut_buf, cap));
    written = view_products_asked_words(vp_image(), change, &buffer);
    CHECK(test, cap == 0u ? written == 0u : written < cap);
    CHECK(test, (unsigned char)dc_cut_buf[cap] == DC_GUARD);
    CHECK(test, view_products_kit_valid_utf8_cyrillic((const unsigned char *)dc_cut_buf, written));
}

static void dc_test_asked_cyrillic_and_every_buffer_size(ctest_t *test) {
    core_buf_t buffer;
    items_change_info change = {.kind = POS_CHANGE_UPDATE, .mask = POS_FIELDS_ALL, .group = 77, .price_cents = 12345,
                                .forbid = 0, .name = core_str_from_cstr(dc_cyr_name)};
    CHECK(test, vp_reset());
    CHECK(test, vp_group(77, dc_cyr_cat));
    CHECK_EQ_U64(test, strlen(dc_cyr_name), 56);
    CHECK_EQ_U64(test, strlen(dc_cyr_cat), 56);
    CHECK(test, core_buf_init(&buffer, dc_cut_buf, 257));
    size_t full_len = view_products_asked_words(vp_image(), &change, &buffer);
    CHECK_EQ_U64(test, full_len, 156);
    for (size_t cap = 0; cap <= full_len + 1u; cap++) dc_check_cut(test, &change, cap);
    CHECK_EQ_U64(test, view_products_asked_words(NULL, &change, &buffer), 0);
}

static bool dc_seed_changes(uint32_t count) {
    if (!vp_many_products(count > 0u ? count : 1u)) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!vp_retire(index + 1u, 1000u + index, 1u)) return false;
    }
    return true;
}

static void dc_expect_count(ctest_t *test, uint32_t offset, uint32_t rows, uint64_t rest) {
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, dc_open(0, offset, &data, &fixed));
    CHECK_EQ_U64(test, view_products_kit_row_count(&data), rows);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, 5), rest);
}

static void dc_test_counts_and_offsets(ctest_t *test) {
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, vp_menu());
    CHECK(test, dc_open(0, 0, &data, &fixed));
    CHECK_EQ_U64(test, fixed.bytes, 0);
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, dc_seed_changes(1));
    dc_expect_count(test, 0, 1, 0);
    CHECK(test, dc_seed_changes(40));
    dc_expect_count(test, 0, 40, 0);
    CHECK(test, dc_seed_changes(41));
    dc_expect_count(test, 0, 40, 1);
    dc_expect_count(test, 1, 40, 0);
    dc_expect_count(test, 41, 0, 0);
    dc_expect_count(test, 42, 0, 0);
    dc_expect_count(test, UINT32_MAX, 0, 0);
    CHECK(test, dc_seed_changes(256));
    dc_expect_count(test, 0, 40, 216);
    dc_expect_count(test, 240, 16, 0);
}

static void dc_test_text_and_data_same_ids(ctest_t *test) {
    call_reply fixed = {0};
    core_buf_t buffer;
    rows_data data;
    uint32_t text_count;
    CHECK(test, vp_menu());
    CHECK(test, vp_add_tonic(0));
    CHECK(test, vp_retire(2, 17, 1));
    CHECK(test, vp_update(3, 22, POS_FIELD_PRICE, 220));
    CHECK(test, dc_ask(0, 0, view_products_kit_text_conn, &fixed));
    CHECK(test, core_buf_init(&buffer, dc_text_buf, sizeof dc_text_buf));
    CHECK_EQ_U64(test, rows_render(dc_reply_buf + CALL_REPLY_BYTES, fixed.bytes, &buffer), ROWS_RENDERED);
    text_count = view_products_kit_parse_text_ids(core_buf_cstr(&buffer), (uint32_t)core_buf_len(&buffer),
                                                  dc_text_ids, DC_IDS_CAP);
    CHECK_EQ_U64(test, text_count, 3);
    CHECK(test, dc_open(0, 0, &data, &fixed));
    CHECK_EQ_U64(test, view_products_kit_read_page_ids(&data, dc_page_ids, DC_IDS_CAP), text_count);
    for (uint32_t index = 0; index < text_count; index++) CHECK_EQ_STR(test, dc_text_ids[index], dc_page_ids[index]);
}

static bool dc_seed_missing_product(void) {
    vp_change_spec orphan = {.change = 1, .rev = 1, .key = 99, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_NAME,
                             .name = "Ghost XL"};
    vp_change_spec nameless = {.change = 2, .rev = 1, .key = 100, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE,
                               .price_cents = 500};
    return vp_menu() && vp_change(&orphan) && vp_change(&nameless) && vp_update(3, 17, POS_FIELD_PRICE, 660);
}

static bool dc_drop_item_slot_zero(void) {
    memcpy(&dc_menu_copy, vp_image(), sizeof dc_menu_copy);
    memset(&dc_menu_copy.items[0], 0, sizeof dc_menu_copy.items[0]);
    return evtest_kit_preset(vp_kit(), "pos.menu", &dc_menu_copy, sizeof dc_menu_copy) == EVTEST_OK;
}

static bool dc_check_missing_error(void) {
    call_reply fixed = {0};
    return dc_ask(999, 0, view_products_kit_page_conn, &fixed) && fixed.is_error == 1u && fixed.bytes == 0u &&
           rows_look_why(&fixed) == NULL;
}

static void dc_test_missing_product_and_one_edge_cases(ctest_t *test) {
    CHECK(test, dc_seed_missing_product());
    CHECK(test, dc_open_has(0, "new-99", "name", "Ghost XL"));
    CHECK(test, dc_open_has(0, "new-100", "name", "(no name)"));
    CHECK(test, dc_open_has(0, "17", "name", "Gin tonic"));
    CHECK(test, dc_drop_item_slot_zero());
    CHECK(test, dc_open_has(0, "new-1", "name", "(no name)"));
    CHECK(test, dc_open_has(vp_key_of(18), "18", "asked", NULL));
    CHECK(test, dc_open_has(vp_key_of(18), "18", "sync", "in_the_till"));
    CHECK(test, dc_check_missing_error());
}

static bool dc_apply_and_check_gone(uint32_t key) {
    return vp_applied(1, key, 17) && dc_open_has(key, "17", "sync", "in_the_till") && dc_open_has(key, "17", "asked", NULL);
}

static void dc_test_applied_and_replaced_change(ctest_t *test) {
    vp_change_spec first = {.change = 1, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE, .price_cents = 660};
    vp_change_spec second = {.change = 1, .rev = 2, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE, .price_cents = 690};
    CHECK(test, vp_menu());
    first.key = vp_key_of(17);
    second.key = first.key;
    CHECK(test, vp_change(&first));
    CHECK(test, dc_open_has(first.key, "17", "asked", "price 6.60"));
    CHECK(test, vp_failed(1, 1, "Too high"));
    CHECK(test, dc_open_has(first.key, "17", "sync", "refused"));
    CHECK(test, vp_change(&second));
    CHECK(test, dc_open_has(first.key, "17", "asked", "price 6.90"));
    CHECK(test, dc_apply_and_check_gone(second.key));
}

static bool dc_json_name_eq(const json_value_t *root, size_t index, const char *expected) {
    core_str_t value = {0};
    return json_get_str(json_obj_get(json_at(root, index), core_str_from_cstr("name")), &value) &&
           core_str_eq(value, core_str_from_cstr(expected));
}

static bool dc_json_names_match(const rows_data *data, const char *first_name, const char *second_name) {
    core_buf_t buffer;
    json_writer_t writer;
    core_arena_t arena;
    const json_value_t *root = NULL;
    rows_words words = {.place = dc_mask_buf, .capacity = sizeof dc_mask_buf,
                        .shown = dc_identity_cleaner, .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    if (!core_buf_init(&buffer, dc_json_buf, sizeof dc_json_buf) || !json_w_init(&writer, &buffer)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(data, &place)) {
        if (!rows_data_write(data, place, &words, &writer)) return false;
    }
    json_w_end_array(&writer);
    if (!json_w_done(&writer)) return false;
    (void)core_arena_init(&arena, dc_arena_buf, sizeof dc_arena_buf);
    if (json_parse(&arena, core_buf_str(&buffer), NULL, (json_output_t){&root, NULL}) != JSON_OK || json_len(root) != 2u) return false;
    return dc_json_name_eq(root, 0, first_name) && dc_json_name_eq(root, 1, second_name);
}

static bool dc_no_marks(const unsigned char *bytes, uint32_t length) {
    static const char *const marks[] = {"ZQ-INV-MARK", "ZQ-HELD-MARK", "987654321", "876543210", "765432109", "654321098"};
    static const uint32_t nums[] = {987654321u, 876543210u, 765432109u, 654321098u};
    for (size_t index = 0; index < 6u; index++) {
        if (view_products_kit_bytes_hold(bytes, length, marks[index], strlen(marks[index]))) return false;
    }
    for (size_t index = 0; index < 4u; index++) {
        if (view_products_kit_bytes_hold(bytes, length, &nums[index], 4)) return false;
    }
    return true;
}

static bool dc_seed_hostile_and_marked(void) {
    pos_put_item marked = vp_put_of(17, 650, VP_COCKTAILS);
    marked.tax_group = 987654321u;
    marked.unit = 876543210u;
    vp_copy(marked.inv, sizeof marked.inv, "ZQ-INV-MARK");
    if (!vp_reset() || !vp_group(VP_COCKTAILS, "Cocktails") || !vp_put(&marked, "Bad\x01\"\\{\nName")) return false;
    if (!vp_item(18, 650, VP_COCKTAILS, "Good") || !vp_update(1, 17, POS_FIELD_PRICE, 660)) return false;
    if (!vp_held(1, "ZQ-HELD-MARK") || !vp_update(2, 18, POS_FIELD_PRICE, 700)) return false;
    memcpy(&dc_menu_copy, vp_image(), sizeof dc_menu_copy);
    dc_menu_copy.changes[0].change = 765432109u;
    dc_menu_copy.changes[0].rev = 654321098u;
    vp_copy(dc_menu_copy.items[0].name, sizeof dc_menu_copy.items[0].name, "Bad\xFFName");
    return evtest_kit_preset(vp_kit(), "pos.menu", &dc_menu_copy, sizeof dc_menu_copy) == EVTEST_OK;
}

static void dc_test_hostile_text_json_and_marks(ctest_t *test) {
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, dc_seed_hostile_and_marked());
    CHECK(test, dc_open(0, 0, &data, &fixed));
    CHECK(test, dc_json_names_match(&data, "Good", "?"));
    CHECK(test, dc_no_marks(dc_reply_buf, dc_reply_bytes));
    CHECK(test, dc_open(vp_key_of(17), 0, &data, &fixed));
    CHECK(test, dc_no_marks(dc_reply_buf, dc_reply_bytes));
}

CTEST_SUITE("view_products_data_change", {"tables_and_columns", dc_test_tables_and_columns},
            {"full_change_and_one_rows", dc_test_full_change_and_one_rows}, {"states_in_both_reads", dc_test_states_in_both_reads},
            {"category_lifecycle", dc_test_category_lifecycle}, {"kinds_and_empty_asked", dc_test_kinds_and_empty_asked},
            {"asked_fields_and_prices", dc_test_asked_fields_and_prices},
            {"asked_cyrillic_and_every_buffer_size", dc_test_asked_cyrillic_and_every_buffer_size},
            {"counts_and_offsets", dc_test_counts_and_offsets}, {"text_and_data_same_ids", dc_test_text_and_data_same_ids},
            {"missing_product_and_one_edge_cases", dc_test_missing_product_and_one_edge_cases},
            {"applied_and_replaced_change", dc_test_applied_and_replaced_change},
            {"hostile_text_json_and_marks", dc_test_hostile_text_json_and_marks})
