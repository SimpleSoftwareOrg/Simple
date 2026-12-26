#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_data_kit.h"

typedef struct view_categories_state_expect {
    const char *item_id;
    const char *sync_key;
    const char *sync_words;
} view_categories_state_expect;

static bool view_categories_state_test_key_valid(core_str_t key) {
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

static size_t view_categories_state_test_find_column(const rows_table *table, const char *name, bool *found) {
    *found = false;
    for (size_t index = 0; index < table->column_count; index++) {
        if (strcmp(table->columns[index].name, name) != 0) continue;
        *found = true;
        return index;
    }
    return 0u;
}

static void view_categories_state_test_check_pair_meta(ctest_t *test, const rows_table *table,
                                                       const char *state_name, const char *words_name) {
    bool found_state = false;
    bool found_words = false;
    size_t state_index = view_categories_state_test_find_column(table, state_name, &found_state);
    size_t words_index = view_categories_state_test_find_column(table, words_name, &found_words);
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

static void view_categories_state_test_table_meta(ctest_t *test) {
    CHECK(test, rows_table_sound(&view_categories_list_table));
    CHECK(test, rows_table_told(&view_categories_list_table));
    view_categories_state_test_check_pair_meta(test, &view_categories_list_table, "sync", "sync_words");
}

static bool view_categories_state_test_seed(void) {
    vc_category_spec refused = {.change = 3, .rev = 1, .group = VC_HOT, .order = 4, .kind = POS_CHANGE_UPDATE,
                                .mask = POS_CATEGORY_FIELD_ORDER};
    return vc_listed_menu() && vc_group(20, "Plain") && vc_local_category(1, 2, "Patio") &&
           vc_category_update(&refused) && vc_category_failed(3, "Duplicate label");
}

static void view_categories_state_test_check_all_rows(ctest_t *test, const rows_data *data) {
    char digits[ROWS_DIGITS_BYTES];
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        core_str_t key = vc_data_cell(data, place, "sync", digits);
        core_str_t words = vc_data_cell(data, place, "sync_words", digits);
        CHECK_EQ_U64(test, key.ptr != NULL, words.ptr != NULL);
        if (key.ptr != NULL) CHECK(test, view_categories_state_test_key_valid(key));
    }
}

static void view_categories_state_test_check_expect(ctest_t *test, const rows_data *data,
                                                    const view_categories_state_expect *expect) {
    rows_place place = {0};
    CHECK(test, vc_data_find_id(data, expect->item_id, &place));
    if (expect->sync_key == NULL) {
        CHECK(test, !vc_data_has_cell(data, place, "sync"));
        CHECK(test, !vc_data_has_cell(data, place, "sync_words"));
        return;
    }
    CHECK(test, vc_data_cell_eq(data, place, "sync", expect->sync_key));
    CHECK(test, vc_data_cell_eq(data, place, "sync_words", expect->sync_words));
}

static void view_categories_state_test_pairs_in_list(ctest_t *test) {
    static vc_data_reply reply;
    static const view_categories_state_expect cases[] = {
        {"5", "in_the_till", "In the till"},
        {"7", "refused", "Refused by the till"},
        {"new-2", "not_yet", "Not in the till yet"},
        {"20", NULL, NULL},
    };
    CHECK(test, view_categories_state_test_seed());
    CHECK(test, vc_data_open_list(&reply));
    view_categories_state_test_check_all_rows(test, &reply.data);
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        view_categories_state_test_check_expect(test, &reply.data, &cases[index]);
    }
}

CTEST_SUITE("view_categories_state",
            {"table_meta", view_categories_state_test_table_meta},
            {"pairs_in_list", view_categories_state_test_pairs_in_list})
