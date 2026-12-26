#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"
#include "systems/money/pos/view_products/tests/view_products_data_kit.h"

typedef struct view_products_state_pair_expect {
    uint32_t pos_id;
    const char *item_id;
    const char *column;
    const char *words_column;
    const char *expected_key;
    const char *expected_words;
} view_products_state_pair_expect;

typedef struct view_products_state_reply {
    unsigned char bytes[VP_DIRECT_BYTES];
    uint32_t length;
    call_reply fixed;
} view_products_state_reply;

static view_products_state_reply view_products_state_holder;

static bool view_products_state_test_key_valid(core_str_t key) {
    if (key.len == 0u) return false;
    unsigned char first = (unsigned char)key.ptr[0];
    if (first < (unsigned char)'a' || first > (unsigned char)'z') return false;
    for (size_t index = 1; index < key.len; index++) {
        unsigned char byte = (unsigned char)key.ptr[index];
        bool lower = byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
        bool digit = byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
        if (!lower && !digit && byte != (unsigned char)'_') return false;
    }
    return true;
}

static size_t view_products_state_test_find_column(const rows_table *table, const char *name, bool *found) {
    *found = false;
    for (size_t index = 0; index < table->column_count; index++) {
        if (strcmp(table->columns[index].name, name) != 0) continue;
        *found = true;
        return index;
    }
    return 0u;
}

static void view_products_state_test_check_pair_meta(ctest_t *test, const rows_table *table,
                                                     const char *state_name, const char *words_name) {
    bool found_state = false;
    bool found_words = false;
    size_t state_index = view_products_state_test_find_column(table, state_name, &found_state);
    size_t words_index = view_products_state_test_find_column(table, words_name, &found_words);
    CHECK(test, found_state && found_words);
    CHECK_EQ_U64(test, words_index, state_index + 1u);
    const rows_field *state_col = &table->columns[state_index];
    const rows_field *words_col = &table->columns[words_index];
    CHECK_EQ_U64(test, state_col->kind, ROWS_COLUMN_STATE);
    CHECK_EQ_U64(test, state_col->words_of, 0);
    CHECK_EQ_U64(test, words_col->kind, ROWS_COLUMN_WORDS);
    CHECK_EQ_U64(test, words_col->shape, state_col->shape);
    CHECK_EQ_U64(test, words_col->rank, state_col->rank);
    CHECK_EQ_U64(test, words_col->class, state_col->class);
    CHECK_EQ_STR(test, words_col->label, state_col->label);
    CHECK_EQ_U64(test, words_col->words_of, state_col->key);
}

static void view_products_state_test_table_meta(ctest_t *test) {
    CHECK(test, rows_table_sound(&view_products_list_table));
    CHECK(test, rows_table_told(&view_products_list_table));
    CHECK(test, rows_table_sound(&view_products_changes_table));
    CHECK(test, rows_table_told(&view_products_changes_table));
    CHECK(test, rows_table_sound(&view_products_one_table));
    CHECK(test, rows_table_told(&view_products_one_table));
    view_products_state_test_check_pair_meta(test, &view_products_list_table, "sale", "sale_words");
    view_products_state_test_check_pair_meta(test, &view_products_list_table, "sync", "sync_words");
    view_products_state_test_check_pair_meta(test, &view_products_changes_table, "sync", "sync_words");
    view_products_state_test_check_pair_meta(test, &view_products_one_table, "sale", "sale_words");
    view_products_state_test_check_pair_meta(test, &view_products_one_table, "sync", "sync_words");
}

static bool view_products_state_test_open(const pos_answered_products *asked, const rows_table *table, rows_data *data) {
    ev_head head;
    const unsigned char *payload = NULL;
    pos_answered_products copy = *asked;
    copy.call.ticket.conn = view_products_kit_page_conn;
    if (vp_deliver(&copy, (const unsigned char *)"", 0u) != EVTEST_OK) return false;
    if (evtest_output_count(&vp_kit()->bench) != 1u) return false;
    if (!evtest_output(&vp_kit()->bench, 0, &head, &payload) || head.kind != POS_CALL_REPLY) return false;
    if (head.len > sizeof view_products_state_holder.bytes || head.len < CALL_REPLY_BYTES) return false;
    memcpy(view_products_state_holder.bytes, payload, head.len);
    view_products_state_holder.length = head.len;
    view_products_kit_bytes raw = {view_products_state_holder.bytes, view_products_state_holder.length, 0};
    return view_products_kit_open_payload(&raw, table, data, &view_products_state_holder.fixed);
}

static void view_products_state_test_check_both_or_neither(ctest_t *test, const rows_data *data,
                                                           const char *state_col, const char *words_col) {
    char digits[ROWS_DIGITS_BYTES];
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        core_str_t key = rows_data_text(data, place, core_str_from_cstr(state_col), digits);
        core_str_t words = rows_data_text(data, place, core_str_from_cstr(words_col), digits);
        CHECK_EQ_U64(test, key.ptr != NULL, words.ptr != NULL);
        if (key.ptr != NULL) CHECK(test, view_products_state_test_key_valid(key));
    }
}

static bool view_products_state_test_seed_list(void) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    vp_change_spec tonic = {.change = 3, .rev = 1, .key = 10, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL,
                            .price_cents = 320, .group = VP_SOFT, .name = "Tonic"};
    deleted.status = POS_STATUS_DELETED;
    if (!vp_menu() || !vp_put(&deleted, "Old") || !vp_item(80, 350, VP_SPECIALS, "Gone")) return false;
    if (!vp_pull_complete(75, 1) || !vp_update(1, 22, POS_FIELD_PRICE, 220)) return false;
    return vp_failed(1, 1, "Item locked") && vp_change(&tonic);
}

static void view_products_state_test_check_expect(ctest_t *test, const rows_data *data,
                                                  const view_products_state_pair_expect *expect) {
    view_products_kit_pair pairs[2] = {
        {expect->column, expect->expected_key},
        {expect->words_column, expect->expected_words},
    };
    CHECK(test, view_products_kit_row_matches(data, expect->item_id, pairs, 2));
}

static void view_products_state_test_list_pairs(ctest_t *test) {
    static const view_products_state_pair_expect cases[] = {
        {17, "17", "sale", "sale_words", "on_sale", "On sale"},
        {31, "31", "sale", "sale_words", "not_on_sale", "Not on sale now"},
        {70, "70", "sale", "sale_words", "deleted", "Deleted at the till"},
        {80, "80", "sale", "sale_words", "gone", "Gone from the till"},
        {17, "17", "sync", "sync_words", "in_the_till", "In the till"},
        {22, "22", "sync", "sync_words", "refused", "Refused by the till"},
        {0, "new-10", "sync", "sync_words", "not_yet", "Not in the till yet"},
        {70, "70", "sync", "sync_words", NULL, NULL},
        {80, "80", "sync", "sync_words", NULL, NULL},
    };
    pos_answered_products asked = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    rows_data data;
    asked.include_retired = 1;
    CHECK(test, view_products_state_test_seed_list());
    CHECK(test, view_products_state_test_open(&asked, &view_products_list_table, &data));
    view_products_state_test_check_both_or_neither(test, &data, "sale", "sale_words");
    view_products_state_test_check_both_or_neither(test, &data, "sync", "sync_words");
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        view_products_state_test_check_expect(test, &data, &cases[index]);
    }
}

static bool view_products_state_test_seed_items(void) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    if (!vp_menu() || !vp_put(&deleted, "Old") || !vp_item(80, 350, VP_SPECIALS, "Gone")) return false;
    return vp_pull_complete(75, 1) && vp_local_category(1, 1, "WaitCat") &&
           vp_local_category(2, 2, "RefCat") && vp_category_failed(2, "Group denied");
}

static bool view_products_state_test_seed_changes(void) {
    vp_change_spec wait_cat = {.change = 4, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                               .group = POS_GROUP_LOCAL + 1u};
    vp_change_spec bad_cat = {.change = 5, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                              .group = POS_GROUP_LOCAL + 2u};
    if (!view_products_state_test_seed_items()) return false;
    if (!vp_update(1, 17, POS_FIELD_PRICE, 660) || !vp_failed(1, 1, "Item locked")) return false;
    if (!vp_update(3, 22, POS_FIELD_PRICE, 210)) return false;
    wait_cat.key = vp_key_of(23);
    bad_cat.key = vp_key_of(30);
    return vp_change(&wait_cat) && vp_change(&bad_cat);
}

static void view_products_state_test_changes_pairs(ctest_t *test) {
    static const view_products_state_pair_expect cases[] = {
        {17, "17", "sync", "sync_words", "refused", "Refused by the till"},
        {22, "22", "sync", "sync_words", "not_yet", "Not in the till yet"},
        {23, "23", "sync", "sync_words", "waits_for_category", "Waiting for its category"},
        {30, "30", "sync", "sync_words", "category_refused", "Its category was refused"},
    };
    pos_answered_products asked = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    rows_data data;
    CHECK(test, view_products_state_test_seed_changes());
    CHECK(test, view_products_state_test_open(&asked, &view_products_changes_table, &data));
    view_products_state_test_check_both_or_neither(test, &data, "sync", "sync_words");
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        view_products_state_test_check_expect(test, &data, &cases[index]);
    }
}

static void view_products_state_test_one_pairs(ctest_t *test) {
    static const view_products_state_pair_expect cases[] = {
        {17, "17", "sync", "sync_words", "refused", "Refused by the till"},
        {22, "22", "sync", "sync_words", "not_yet", "Not in the till yet"},
        {23, "23", "sync", "sync_words", "waits_for_category", "Waiting for its category"},
        {30, "30", "sync", "sync_words", "category_refused", "Its category was refused"},
        {18, "18", "sync", "sync_words", "in_the_till", "In the till"},
        {18, "18", "sale", "sale_words", "on_sale", "On sale"},
        {31, "31", "sale", "sale_words", "not_on_sale", "Not on sale now"},
        {70, "70", "sale", "sale_words", "deleted", "Deleted at the till"},
        {70, "70", "sync", "sync_words", NULL, NULL},
        {80, "80", "sale", "sale_words", "gone", "Gone from the till"},
        {80, "80", "sync", "sync_words", NULL, NULL},
    };
    CHECK(test, view_products_state_test_seed_changes());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        pos_answered_products asked = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
        rows_data data;
        asked.key = vp_key_of(cases[index].pos_id);
        CHECK(test, view_products_state_test_open(&asked, &view_products_one_table, &data));
        view_products_state_test_check_both_or_neither(test, &data, "sale", "sale_words");
        view_products_state_test_check_both_or_neither(test, &data, "sync", "sync_words");
        view_products_state_test_check_expect(test, &data, &cases[index]);
    }
}

CTEST_SUITE("view_products_state",
            {"table_meta", view_products_state_test_table_meta},
            {"list_pairs", view_products_state_test_list_pairs},
            {"changes_pairs", view_products_state_test_changes_pairs},
            {"one_pairs", view_products_state_test_one_pairs})
