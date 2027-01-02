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

static void mark_day(costs_book *book, int32_t day, uint8_t state) {
    uint32_t packed = (uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u + (state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u);
    book->days[book->n_days] = packed & UINT16_MAX;
    book->n_days++;
}

static const char *list_at(const costs_book *book, int32_t today) {
    static const money_venue_venue venue;
    costs_words_from from = {.book = book, .venue = &venue, .day = today};
    core_buf_t buffer;
    memset(words_out, 0, sizeof words_out);
    if (!core_buf_init(&buffer, words_out, sizeof words_out - 1u)) return "";
    costs_words_list(&buffer, &from);
    words_out[core_buf_len(&buffer)] = '\0';
    return words_out;
}

static void t_list_costs_names_recent_marked_days_only(ctest_t *test) {
    static costs_book book;
    int32_t today = MONEY_COSTS_DAYS_FIRST + 100;
    const char *text;
    memset(&book, 0, sizeof book);
    CHECK(test, strstr(list_at(&book, today), "Marked days:") == NULL);
    mark_day(&book, today - 62, MONEY_COSTS_DAY_IS_TILL);
    CHECK(test, strstr(list_at(&book, today), "Marked days:") == NULL);
    mark_day(&book, today - 61, MONEY_COSTS_DAY_IS_TILL);
    mark_day(&book, today - 1, MONEY_COSTS_DAY_IS_NIGHT);
    mark_day(&book, today + 1, MONEY_COSTS_DAY_IS_TILL);
    text = list_at(&book, today);
    CHECK(test, strstr(text, "Marked days: only the till 2020-02-09; night 2020-04-09.\n") != NULL);
}

CTEST_SUITE("costs_words",
            {"share_of_door_prints_negative_rate_with_minus", t_share_of_door_prints_negative_rate_with_minus},
            {"share_of_door_prints_rate_above_u32_in_full", t_share_of_door_prints_rate_above_u32_in_full},
            {"share_of_door_prints_positive_rate_as_percent", t_share_of_door_prints_positive_rate_as_percent},
            {"list_costs_names_recent_marked_days_only", t_list_costs_names_recent_marked_days_only})
