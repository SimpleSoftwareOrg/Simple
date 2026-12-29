#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

enum { LINE_ADDED_BYTES = 20, NAME_BYTES = 4, OCTOBER_LAST = 20757, NOVEMBER_FIRST = 20758, JUNE_LAST = 20634, JULY_FIRST = 20635 };

static const int64_t OCTOBER_ENDS_US = 1793483999999999;
static const int64_t JUNE_ENDS_US = 1782853199999999;
static const unsigned char STORED_LINE[LINE_ADDED_BYTES] = {1, 0, 0, 0, 1, 0, 0, 0, 7, 0, 0, 0, MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST,
                                                            NAME_BYTES, 0, 'L', 'a', 'm', 'p'};

static costs_state state;
static costs_state again;

static void replay(costs_state *into, int64_t time_us) {
    const ev_head head = {.len = LINE_ADDED_BYTES, .kind = MONEY_COSTS_LINE_ADDED, .seq = 1, .time_us = time_us};
    _Alignas(8) unsigned char payload[LINE_ADDED_BYTES];
    memcpy(payload, STORED_LINE, sizeof payload);
    memset(into, 0, sizeof *into);
    costs_module.selectors[0].folds[0].fold(&into->book, &head, payload);
}

static int32_t day_at(int64_t time_us) {
    replay(&state, time_us);
    return state.book.line[0].added_day;
}

static void t_a_line_of_an_old_log_gets_the_day_of_its_event(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(money_costs_line_added) + NAME_BYTES, LINE_ADDED_BYTES);
    CHECK_EQ_I64(test, day_at(OCTOBER_ENDS_US), OCTOBER_LAST);
    CHECK_EQ_U64(test, state.book.n_refused, 0);
    CHECK_EQ_U64(test, state.book.n_lines, 1);
    CHECK(test, memcmp(state.book.line[0].name, "Lamp", NAME_BYTES) == 0);
    replay(&again, OCTOBER_ENDS_US);
    CHECK(test, memcmp(&state, &again, sizeof state) == 0);
}

static void t_the_day_turns_at_local_midnight(ctest_t *test) {
    CHECK_EQ_I64(test, day_at(OCTOBER_ENDS_US), OCTOBER_LAST);
    CHECK_EQ_I64(test, day_at(OCTOBER_ENDS_US + 1), NOVEMBER_FIRST);
    CHECK_EQ_I64(test, day_at(JUNE_ENDS_US), JUNE_LAST);
    CHECK_EQ_I64(test, day_at(JUNE_ENDS_US + 1), JULY_FIRST);
}

static void t_the_first_adding_counts(ctest_t *test) {
    const ev_head later = {.time_us = OCTOBER_ENDS_US + 1};
    const ev_bytes name = {.bytes = (const unsigned char *)"Lights", .len = 6};
    money_costs_line_renamed renamed = {.fact = 2, .line = 1, .name_bytes = 6};
    money_costs_rate_set ended = {.fact = 3, .line = 1, .since_day = NOVEMBER_FIRST, .state = MONEY_COSTS_RATE_IS_ENDED};
    replay(&state, OCTOBER_ENDS_US);
    costs_book_on_line_renamed(&state.book, &later, &renamed, name);
    costs_book_on_rate_set(&state.book, &later, &ended, (ev_bytes){.len = 0});
    CHECK_EQ_U64(test, state.book.n_refused, 0);
    CHECK_EQ_U64(test, state.book.line[0].fact, 3);
    CHECK_EQ_U64(test, state.book.line[0].name_bytes, 6);
    CHECK_EQ_I64(test, state.book.line[0].added_day, OCTOBER_LAST);
}

CTEST_SUITE("costs_added_day",
            {"a_line_of_an_old_log_gets_the_day_of_its_event", t_a_line_of_an_old_log_gets_the_day_of_its_event},
            {"the_day_turns_at_local_midnight", t_the_day_turns_at_local_midnight},
            {"the_first_adding_counts", t_the_first_adding_counts})
