#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_data_kit.h"

typedef struct recipes_ask_state_expect {
    const char *product_id;
    const char *arguments;
    const char *expected_key;
    const char *expected_words;
} recipes_ask_state_expect;

static bool recipes_ask_state_test_key_valid(core_str_t key) {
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

static size_t recipes_ask_state_test_find_column(const rows_table *table, const char *name, bool *found) {
    *found = false;
    for (size_t index = 0; index < table->column_count; index++) {
        if (strcmp(table->columns[index].name, name) != 0) continue;
        *found = true;
        return index;
    }
    return 0u;
}

static void recipes_ask_state_test_check_pair_meta(ctest_t *test, const rows_table *table,
                                                   const char *state_name, const char *words_name) {
    bool found_state = false;
    bool found_words = false;
    size_t state_index = recipes_ask_state_test_find_column(table, state_name, &found_state);
    size_t words_index = recipes_ask_state_test_find_column(table, words_name, &found_words);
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

static void recipes_ask_state_test_table_meta(ctest_t *test) {
    CHECK(test, rows_table_sound(&recipes_ask_product_table));
    CHECK(test, rows_table_told(&recipes_ask_product_table));
    recipes_ask_state_test_check_pair_meta(test, &recipes_ask_product_table, "state", "state_words");
}

static bool recipes_ask_state_test_seed(void) {
    static const recipes_part gin_tonic[] = {{BENCH_GIN, 40000}, {BENCH_TONIC, 100000}};
    if (!recipes_ask_bench_reset()) return false;
    bench_recipe(BENCH_GIN_TONIC, 2, gin_tonic);
    bench_recipe(BENCH_ENTRY, 0, NULL);
    return bench_menu();
}

static bool recipes_ask_state_test_find_row(const rows_data *data, const char *product_id, rows_place *found) {
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        if (!recipes_ask_kit_text_is(data, place, "id", product_id)) continue;
        *found = place;
        return true;
    }
    return false;
}

static void recipes_ask_state_test_check_all_rows(ctest_t *test, const rows_data *data) {
    char digits[ROWS_DIGITS_BYTES];
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        core_str_t key = rows_data_text(data, place, core_str_from_cstr("state"), digits);
        core_str_t words = rows_data_text(data, place, core_str_from_cstr("state_words"), digits);
        CHECK_EQ_U64(test, key.ptr != NULL, words.ptr != NULL);
        CHECK(test, key.ptr != NULL);
        CHECK(test, recipes_ask_state_test_key_valid(key));
    }
}

static const recipes_ask_state_expect recipes_ask_state_cases[] = {
    {"201", "{\"product\":201}", "stock_item", "Stock item"},
    {"102", "{\"product\":102}", "no_recipe_yet", "No recipe yet"},
    {"118", "{\"product\":118}", "uses_no_stock", "Uses no stock"},
    {"101", "{\"product\":101}", "recipe", "Recipe"},
};

static void recipes_ask_state_test_list_pairs(ctest_t *test) {
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, recipes_ask_state_test_seed());
    CHECK(test, recipes_ask_kit_open(RECIPES_TOOL_LIST, "{}", &fixed, &data));
    recipes_ask_state_test_check_all_rows(test, &data);
    for (size_t index = 0; index < sizeof recipes_ask_state_cases / sizeof recipes_ask_state_cases[0]; index++) {
        rows_place row = {0};
        CHECK(test, recipes_ask_state_test_find_row(&data, recipes_ask_state_cases[index].product_id, &row));
        CHECK(test, recipes_ask_kit_text_is(&data, row, "state", recipes_ask_state_cases[index].expected_key));
        CHECK(test, recipes_ask_kit_text_is(&data, row, "state_words", recipes_ask_state_cases[index].expected_words));
    }
}

static void recipes_ask_state_test_get_pairs(ctest_t *test) {
    CHECK(test, recipes_ask_state_test_seed());
    for (size_t index = 0; index < sizeof recipes_ask_state_cases / sizeof recipes_ask_state_cases[0]; index++) {
        call_reply fixed = {0};
        rows_data data;
        rows_place row = {0};
        CHECK(test, recipes_ask_kit_open(RECIPES_TOOL_GET, recipes_ask_state_cases[index].arguments, &fixed, &data));
        recipes_ask_state_test_check_all_rows(test, &data);
        CHECK(test, rows_data_next(&data, &row));
        CHECK(test, recipes_ask_kit_text_is(&data, row, "state", recipes_ask_state_cases[index].expected_key));
        CHECK(test, recipes_ask_kit_text_is(&data, row, "state_words", recipes_ask_state_cases[index].expected_words));
    }
}

CTEST_SUITE("recipes_ask_state",
            {"table_meta", recipes_ask_state_test_table_meta},
            {"list_pairs", recipes_ask_state_test_list_pairs},
            {"get_pairs", recipes_ask_state_test_get_pairs})
