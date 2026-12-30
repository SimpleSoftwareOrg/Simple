#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_ask/costs_ask.h"

enum {
    ASK_ARENA_BYTES = 16384,
    ASK_TEXT_BYTES = 4096,
    ASK_OWNER = 1,
    ASK_RATE_FACT = 2,
    ASK_RATE_NEGATIVE = -500,
    ASK_RATE_POSITIVE = 500,
    ASK_LINE_NAME_BYTES = 10
};

static const int64_t ask_rate_over_u32 = 4294967297LL;
static const char ask_line_name[] = "Door share";
static const char ask_day_text[] = "2026-03-01";
static const char ask_rate_args[] = "{\"line\":\"Door share\",\"from\":\"2026-03-01\",\"amount\":6,\"vat\":0}";

static _Alignas(8) unsigned char ask_arena_room[ASK_ARENA_BYTES];
static char ask_text_room[ASK_TEXT_BYTES];
static costs_book ask_book;
static money_venue_venue ask_venue;
static money_sales_shared_sales ask_sales;
static money_venue_shifts_shift ask_shifts[MONEY_VENUE_PER_EVENT];
static costs_ask_plan ask_plan;

static void ask_setup_line(int32_t day) {
    ask_book.line[0] = (costs_line){.fact = ASK_RATE_FACT,
                                    .added_day = day,
                                    .how = MONEY_COSTS_SHARE_OF_DOOR,
                                    .result = MONEY_COSTS_IS_COST,
                                    .name_bytes = ASK_LINE_NAME_BYTES};
    memcpy(ask_book.line[0].name, ask_line_name, ASK_LINE_NAME_BYTES);
}

static void ask_setup_door_share(int64_t stored_amount, int32_t day) {
    memset(&ask_book, 0, sizeof ask_book);
    memset(&ask_venue, 0, sizeof ask_venue);
    memset(&ask_sales, 0, sizeof ask_sales);
    ask_book.last_fact = ASK_RATE_FACT;
    ask_book.n_lines = 1;
    ask_book.n_rates = 1;
    ask_setup_line(day);
    ask_book.rate[0].said = (money_costs_rate_set){.fact = ASK_RATE_FACT,
                                                   .line = 1,
                                                   .since_day = day,
                                                   .state = MONEY_COSTS_RATE_IS_SET,
                                                   .amount_days = MONEY_COSTS_WEEKDAYS_ALL};
    for (uint32_t weekday = 0; weekday < MONEY_COSTS_WEEKDAYS; weekday++) ask_book.rate[0].said.amounts[weekday] = stored_amount;
    ask_sales.n_nights = 1;
    ask_sales.nights[0].night = day;
}

static const char *ask_replace_door_share(int64_t stored_amount, uint8_t *outcome) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    int32_t day = 0;
    *outcome = 0;
    if (!eutime_day_from_text(core_str_from_cstr(ask_day_text), &day)) return "";
    ask_setup_door_share(stored_amount, day);
    memset(ask_text_room, 0, sizeof ask_text_room);
    if (!core_arena_init(&arena, ask_arena_room, sizeof ask_arena_room)) return "";
    if (!core_buf_init(&text, ask_text_room, sizeof ask_text_room - 1u)) return "";
    if (!args_open(&reader, &arena, core_str_from_cstr(ask_rate_args), &text)) return "";
    reader.today = day;
    costs_ask_in input = {.reader = &reader, .book = &ask_book, .venue = &ask_venue, .sales = &ask_sales,
                          .shifts = ask_shifts, .person = ASK_OWNER, .today = day, .tool = MONEY_TOOL_SET_COST_RATE};
    costs_ask_plan_tool(&input, &ask_plan);
    ask_text_room[core_buf_len(&text)] = '\0';
    *outcome = ask_plan.outcome;
    return ask_text_room;
}

static void t_door_share_range_prints_negative_rate_with_minus(ctest_t *test) {
    uint8_t outcome = 0;
    const char *text = ask_replace_door_share(ASK_RATE_NEGATIVE, &outcome);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_READ);
    CHECK(test, strstr(text, "Until now from -5.00 % to -5.00 %, none on 0.") != NULL);
}

static void t_door_share_range_prints_rate_above_u32_in_full(ctest_t *test) {
    uint8_t outcome = 0;
    const char *text = ask_replace_door_share(ask_rate_over_u32, &outcome);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_READ);
    CHECK(test, strstr(text, "Until now from 42949672.97 % to 42949672.97 %, none on 0.") != NULL);
}

static void t_door_share_range_prints_positive_rate_as_percent(ctest_t *test) {
    uint8_t outcome = 0;
    const char *text = ask_replace_door_share(ASK_RATE_POSITIVE, &outcome);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_READ);
    CHECK(test, strstr(text, "Until now from 5.00 % to 5.00 %, none on 0.") != NULL);
}

CTEST_SUITE("costs_ask",
            {"door_share_range_prints_negative_rate_with_minus", t_door_share_range_prints_negative_rate_with_minus},
            {"door_share_range_prints_rate_above_u32_in_full", t_door_share_range_prints_rate_above_u32_in_full},
            {"door_share_range_prints_positive_rate_as_percent", t_door_share_range_prints_positive_rate_as_percent})
