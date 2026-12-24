#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/price/tests/price_kit.h"

static const int64_t new_day_ms = 1767225600000;
static const char table[] = "model-a\t2025-01-01\t0\t1000000\t100000\t1250000\t2000000\t5000000\tx\n"
                            "model-a\t2026-01-01\t1000\t30\t30\t30\t30\t30\tx\n"
                            "model-a\t2026-01-01\t0\t20\t20\t20\t20\t20\tx\n"
                            "model-b\t2025-01-01\t0\t7\t-\t7\t7\t-\tx\n"
                            "model-c\t2025-01-01\t0\t18446744073709551615\t1\t1\t1\t1\tx\n";

static usage_prices prices;
static usage_cost cost;

static bool prices_answer(const usage_answer *answer) {
    return usage_prices_read(&prices, core_str_from_cstr(table)) == USAGE_PRICES_OK &&
           usage_price_of(&prices, answer, &cost);
}

static void check_cost(ctest_t *test, const price_case *given, uint64_t millionths, uint64_t unpriced) {
    CHECK(test, prices_answer(price_kit_answer(given)));
    CHECK_EQ_U64(test, cost.millionths, millionths);
    CHECK_EQ_U64(test, cost.unpriced_tokens, unpriced);
    CHECK(test, !cost.partial);
}

static void t_all_six_kinds_match_a_hand_count(ctest_t *test) {
    const price_case given = {"model-a", new_day_ms - 1, {3, 500, 10, 60, 65, 25}};
    check_cost(test, &given, 3000000 + 50000000 + 12500000 + 120000000 + 325000000 + 125000000, 0);
}

static void t_an_unknown_model_is_unpriced_and_not_free(ctest_t *test) {
    const price_case given = {"model-x", new_day_ms, {3, 500, 10, 60, 65, 25}};
    check_cost(test, &given, 0, 663);
}

static void t_an_unknown_price_is_unpriced_and_not_free(ctest_t *test) {
    const price_case given = {"model-b", new_day_ms, {3, 500, 10, 60, 65, 25}};
    check_cost(test, &given, 511, 590);
}

static void t_a_day_before_the_first_price_is_unpriced(ctest_t *test) {
    const price_case given = {"model-a", 1735689599999, {3, 0, 0, 0, 0, 0}};
    const price_case first = {"model-a", 1735689600000, {3, 0, 0, 0, 0, 0}};
    check_cost(test, &given, 0, 3);
    check_cost(test, &first, 3000000, 0);
}

static void t_a_price_changes_at_midnight_utc(ctest_t *test) {
    const price_case before = {"model-a", new_day_ms - 1, {1, 0, 0, 0, 0, 0}};
    const price_case after = {"model-a", new_day_ms, {1, 0, 0, 0, 0, 0}};
    check_cost(test, &before, 1000000, 0);
    check_cost(test, &after, 20, 0);
}

static void t_a_prompt_at_the_size_limit_uses_the_lower_row(ctest_t *test) {
    const price_case at_limit = {"model-a", new_day_ms, {100, 200, 300, 400, 5000, 5000}};
    const price_case above = {"model-a", new_day_ms, {100, 200, 300, 401, 5000, 5000}};
    const price_case no_prompt = {"model-a", new_day_ms, {0, 0, 0, 0, 1, 0}};
    check_cost(test, &at_limit, 11000 * 20, 0);
    check_cost(test, &above, 11001 * 30, 0);
    check_cost(test, &no_prompt, 20, 0);
}

static void t_a_model_with_an_added_speed_has_no_row(ctest_t *test) {
    const price_case given = {"model-a+fast", new_day_ms, {1, 0, 0, 0, 2, 0}};
    const price_case shorter = {"model-", new_day_ms, {1, 0, 0, 0, 2, 0}};
    check_cost(test, &given, 0, 3);
    check_cost(test, &shorter, 0, 3);
}

static void t_unknown_cache_writes_make_the_price_partial(ctest_t *test) {
    const price_case given = {"model-a", new_day_ms, {1, 2, 0, 0, 3, 4}};
    static usage_answer answer;
    answer = *price_kit_answer(&given);
    answer.known = (uint8_t)(answer.known & ~((1u << USAGE_WRITE_5M) | (1u << USAGE_WRITE_1H)));
    CHECK(test, prices_answer(&answer));
    CHECK_EQ_U64(test, cost.millionths, 200);
    CHECK_EQ_U64(test, cost.unpriced_tokens, 0);
    CHECK(test, cost.partial);
}

static void check_too_large(ctest_t *test, const price_case *given) {
    static const usage_cost none;
    CHECK(test, !prices_answer(price_kit_answer(given)));
    CHECK_EQ_U64(test, cost.millionths, none.millionths);
    CHECK_EQ_U64(test, cost.unpriced_tokens, none.unpriced_tokens);
    CHECK(test, !cost.partial);
}

static void t_the_largest_counts_are_an_error(ctest_t *test) {
    const price_case prompt = {"model-a", new_day_ms, {UINT64_MAX, 1, 0, 0, 0, 0}};
    const price_case product = {"model-a", new_day_ms, {0, 0, 0, 0, UINT64_MAX / 20 + 1, 0}};
    const price_case sum = {"model-c", new_day_ms, {1, 1, 0, 0, 0, 0}};
    const price_case unpriced = {"model-x", new_day_ms, {0, 0, 0, 0, UINT64_MAX, 1}};
    const price_case early = {"model-a", -1, {1, 0, 0, 0, 0, 0}};
    const price_case largest = {"model-c", new_day_ms, {1, 0, 0, 0, 0, 0}};
    check_too_large(test, &prompt);
    check_too_large(test, &product);
    check_too_large(test, &sum);
    check_too_large(test, &unpriced);
    check_too_large(test, &early);
    check_cost(test, &largest, UINT64_MAX, 0);
}

CTEST_SUITE("usage_price_of", {"all_six_kinds_match_a_hand_count", t_all_six_kinds_match_a_hand_count},
            {"an_unknown_model_is_unpriced_and_not_free", t_an_unknown_model_is_unpriced_and_not_free},
            {"an_unknown_price_is_unpriced_and_not_free", t_an_unknown_price_is_unpriced_and_not_free},
            {"a_day_before_the_first_price_is_unpriced", t_a_day_before_the_first_price_is_unpriced},
            {"a_price_changes_at_midnight_utc", t_a_price_changes_at_midnight_utc},
            {"a_prompt_at_the_size_limit_uses_the_lower_row", t_a_prompt_at_the_size_limit_uses_the_lower_row},
            {"a_model_with_an_added_speed_has_no_row", t_a_model_with_an_added_speed_has_no_row},
            {"unknown_cache_writes_make_the_price_partial", t_unknown_cache_writes_make_the_price_partial},
            {"the_largest_counts_are_an_error", t_the_largest_counts_are_an_error})
