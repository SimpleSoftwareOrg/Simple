#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/price/usage_price.h"

enum { TABLE_BYTES = 16384 };

static usage_prices prices;
static char table_text[TABLE_BYTES];

static usage_prices_rc reads(const char *text) {
    return usage_prices_read(&prices, core_str_from_cstr(text));
}

static void t_a_row_is_read_exactly(ctest_t *test) {
    CHECK_EQ_U64(test,
                 reads("model-a\t1970-01-02\t0\t1\t2\t3\t4\t5\tpage "
                       "1\nmodel-a\t1970-01-02\t9\t-\t0\t-\t-\t18446744073709551615\tx\n"),
                 USAGE_PRICES_OK);
    CHECK_EQ_U64(test, prices.count, 2);
    CHECK_EQ_STR(test, prices.rows[0].model, "model-a");
    CHECK_EQ_I64(test, prices.rows[0].from_day, 1);
    CHECK_EQ_U64(test, prices.rows[0].above_prompt, 0);
    CHECK_EQ_U64(test, prices.rows[0].known, (1u << USAGE_PRICE_COLUMNS) - 1u);
    CHECK_EQ_U64(test, prices.rows[0].prices[USAGE_PRICE_FRESH], 1);
    CHECK_EQ_U64(test, prices.rows[0].prices[USAGE_PRICE_CACHE_READ], 2);
    CHECK_EQ_U64(test, prices.rows[0].prices[USAGE_PRICE_WRITE_5M], 3);
    CHECK_EQ_U64(test, prices.rows[0].prices[USAGE_PRICE_WRITE_1H], 4);
    CHECK_EQ_U64(test, prices.rows[0].prices[USAGE_PRICE_OUT], 5);
    CHECK_EQ_U64(test, prices.rows[1].above_prompt, 9);
    CHECK_EQ_U64(test, prices.rows[1].known, (1u << USAGE_PRICE_CACHE_READ) | (1u << USAGE_PRICE_OUT));
    CHECK_EQ_U64(test, prices.rows[1].prices[USAGE_PRICE_OUT], UINT64_MAX);
}

static void t_a_malformed_line_refuses_the_table(ctest_t *test) {
    static const char *const wrong[] = {
        "\n",
        "\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\n",
        "mod\xc3\xa9l\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\n",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\n",
        "m\t2026-02-30\t0\t1\t2\t3\t4\t5\tx\n",
        "m\t2026-1-2\t0\t1\t2\t3\t4\t5\tx\n",
        "m\t2026-01-02\t-\t1\t2\t3\t4\t5\tx\n",
        "m\t2026-01-02\t0\t\t2\t3\t4\t5\tx\n",
        "m\t2026-01-02\t0\t01\t2\t3\t4\t5\tx\n",
        "m\t2026-01-02\t0\t1.5\t2\t3\t4\t5\tx\n",
        "m\t2026-01-02\t0\t-1\t2\t3\t4\t5\tx\n",
        "m\t2026-01-02\t0\t1\t2\t3\t4\t18446744073709551616\tx\n",
        "m\t2026-01-02\t0\t1\t2\t3\t4\t5\n",
        "m\t2026-01-02\t0\t1\t2\t3\t4\t5\t\n",
        "m\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\ty\n",
        "m\t2026-01-02\t0\t1\t2\t3\t4\t5\tx",
    };
    uint32_t index;
    for (index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_U64(test, reads(wrong[index]), USAGE_PRICES_MALFORMED);
        CHECK_EQ_U64(test, prices.line, 1);
        CHECK_EQ_U64(test, prices.count, 0);
    }
    CHECK_EQ_U64(test, reads("m\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\nm\n"), USAGE_PRICES_MALFORMED);
    CHECK_EQ_U64(test, prices.line, 2);
    CHECK_EQ_U64(test, prices.count, 0);
}

static void t_the_same_row_twice_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, reads("m\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\nm\t2026-01-02\t0\t2\t2\t3\t4\t5\tx\n"),
                 USAGE_PRICES_REPEATED);
    CHECK_EQ_U64(test, prices.line, 2);
    CHECK_EQ_U64(test,
                 reads("m\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\nm\t2026-01-02\t7\t2\t2\t3\t4\t5\tx\n"
                       "m\t2026-01-03\t0\t1\t2\t3\t4\t5\tx\nn\t2026-01-02\t0\t1\t2\t3\t4\t5\tx\n"),
                 USAGE_PRICES_OK);
}

static core_str_t table_of(uint32_t rows) {
    static const char row[] = "m\t2026-01-02\t000\t1\t2\t3\t4\t5\tx\n";
    uint32_t index;
    for (index = 0; index < rows; index++) {
        char *place = table_text + index * (sizeof row - 1);
        memcpy(place, row, sizeof row - 1);
        place[13] = (char)('1' + index / 100);
        place[14] = (char)('0' + index / 10 % 10);
        place[15] = (char)('0' + index % 10);
    }
    return (core_str_t){table_text, rows * (sizeof row - 1)};
}

static void t_a_table_has_at_most_256_rows(ctest_t *test) {
    CHECK_EQ_U64(test, usage_prices_read(&prices, table_of(256)), USAGE_PRICES_OK);
    CHECK_EQ_U64(test, prices.count, 256);
    CHECK_EQ_U64(test, usage_prices_read(&prices, table_of(257)), USAGE_PRICES_FULL);
    CHECK_EQ_U64(test, prices.count, 0);
    CHECK_EQ_U64(test, prices.line, 257);
}

CTEST_SUITE("usage_prices_read", {"a_row_is_read_exactly", t_a_row_is_read_exactly},
            {"a_malformed_line_refuses_the_table", t_a_malformed_line_refuses_the_table},
            {"the_same_row_twice_is_refused", t_the_same_row_twice_is_refused},
            {"a_table_has_at_most_256_rows", t_a_table_has_at_most_256_rows})
