#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_words/costs_words.h"

enum { WORDS_ROOM = 256, RATE_NEGATIVE = -500, RATE_POSITIVE = 500, RATE_DAY_MONDAY = 1, RATE_FACT = 3 };
static const int64_t rate_over_u32 = 4294967297LL;

static char words_out[WORDS_ROOM];

static const char *format_share_rate(int64_t amount) {
    money_costs_rate_set rate = {
        .fact = RATE_FACT,
        .line = 1,
        .state = MONEY_COSTS_RATE_IS_SET,
        .amount_days = RATE_DAY_MONDAY,
        .amounts = {amount},
    };
    core_buf_t buffer;
    memset(words_out, 0, sizeof words_out);
    if (!core_buf_init(&buffer, words_out, sizeof words_out - 1u)) return "";
    costs_words_rate_fact(&buffer, MONEY_COSTS_SHARE_OF_DOOR, &rate);
    words_out[core_buf_len(&buffer)] = '\0';
    return words_out;
}

static void t_share_of_door_prints_negative_rate_with_minus(ctest_t *test) {
    const char *text = format_share_rate(RATE_NEGATIVE);
    CHECK(test, strstr(text, "-5.00 %") != NULL);
}

static void t_share_of_door_prints_rate_above_u32_in_full(ctest_t *test) {
    const char *text = format_share_rate(rate_over_u32);
    CHECK(test, strstr(text, "42949672.97 %") != NULL);
}

static void t_share_of_door_prints_positive_rate_as_percent(ctest_t *test) {
    const char *text = format_share_rate(RATE_POSITIVE);
    CHECK(test, strstr(text, "5.00 %") != NULL);
}

CTEST_SUITE("costs_words",
            {"share_of_door_prints_negative_rate_with_minus", t_share_of_door_prints_negative_rate_with_minus},
            {"share_of_door_prints_rate_above_u32_in_full", t_share_of_door_prints_rate_above_u32_in_full},
            {"share_of_door_prints_positive_rate_as_percent", t_share_of_door_prints_positive_rate_as_percent})
