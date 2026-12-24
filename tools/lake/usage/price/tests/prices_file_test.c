#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/price/prices_file.h"
#include "tools/lake/usage/price/tests/price_kit.h"

static usage_prices prices;
static usage_cost cost;

static usage_prices_rc read_file(void) {
    core_str_t text = {(const char *)usage_prices_file, usage_prices_file_len};
    return usage_prices_read(&prices, text);
}

static void t_the_committed_table_is_valid_and_complete(ctest_t *test) {
    uint32_t index;
    CHECK_EQ_U64(test, read_file(), USAGE_PRICES_OK);
    CHECK_EQ_U64(test, prices.count, prices.line);
    CHECK(test, prices.count > 0);
    for (index = 0; index < prices.count; index++) {
        const usage_price_row *row = &prices.rows[index];
        CHECK_EQ_U64(test, row->known, (1u << USAGE_PRICE_COLUMNS) - 1u);
        CHECK(test, row->prices[USAGE_PRICE_CACHE_READ] > 0);
        CHECK(test, row->prices[USAGE_PRICE_CACHE_READ] < row->prices[USAGE_PRICE_FRESH]);
        CHECK_EQ_U64(test, row->prices[USAGE_PRICE_WRITE_5M] * 4, row->prices[USAGE_PRICE_FRESH] * 5);
        CHECK_EQ_U64(test, row->prices[USAGE_PRICE_WRITE_1H], row->prices[USAGE_PRICE_FRESH] * 2);
        CHECK_EQ_U64(test, row->prices[USAGE_PRICE_OUT], row->prices[USAGE_PRICE_FRESH] * 5);
    }
}

static void t_the_committed_table_knows_a_change_and_a_size(ctest_t *test) {
    const price_case before = {"claude-sonnet-5-5", 1791331199999, {0, 1000000, 0, 0, 0, 0}};
    const price_case after = {"claude-sonnet-5-5", 1791331200000, {0, 1000000, 0, 0, 0, 0}};
    const price_case short_prompt = {"claude-haiku-5-5", 1791331200000, {100000, 0, 0, 0, 0, 0}};
    const price_case long_prompt = {"claude-haiku-5-5", 1791331200000, {100001, 0, 0, 0, 0, 0}};
    CHECK_EQ_U64(test, read_file(), USAGE_PRICES_OK);
    CHECK(test, usage_price_of(&prices, price_kit_answer(&before), &cost));
    CHECK_EQ_U64(test, cost.millionths, 200000000000);
    CHECK(test, usage_price_of(&prices, price_kit_answer(&after), &cost));
    CHECK_EQ_U64(test, cost.millionths, 100000000000);
    CHECK(test, usage_price_of(&prices, price_kit_answer(&short_prompt), &cost));
    CHECK_EQ_U64(test, cost.millionths, 10000000000);
    CHECK(test, usage_price_of(&prices, price_kit_answer(&long_prompt), &cost));
    CHECK_EQ_U64(test, cost.millionths, 50000500000);
}

CTEST_SUITE("prices_file", {"the_committed_table_is_valid_and_complete", t_the_committed_table_is_valid_and_complete},
            {"the_committed_table_knows_a_change_and_a_size", t_the_committed_table_knows_a_change_and_a_size})
