#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

enum { MONTH_LINES = 12, MONTH_NIGHTS = 4, MONTH_DOOR = 100000, ONCE_MONTH = 7000, ONCE_NIGHT = 2350, INVESTED = 90000 };

typedef struct month_line {
    uint8_t how;
    uint8_t result;
    uint8_t about;
    uint32_t people;
    int64_t cents;
} month_line;

typedef struct month_sum {
    int64_t result;
    int64_t below;
    uint32_t unsettled;
    uint32_t about;
} month_sum;

static const month_line lines[MONTH_LINES] = {
    {MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, 0, 2, 1100},
    {MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, 0, 3, 2350},
    {MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, 0, 5, 1000},
    {MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST, 0, 1, 5000},
    {MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, 0, 0, 4000},
    {MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, 0, 0, 600},
    {MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_IS_COST, 0, 0, 1000},
    {MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, 0, 0, 200000},
    {MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, 1, 0, 30000},
    {MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, 0, 0, 1500},
    {MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_SET_ASIDE, 0, 0, 800},
    {MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_IS_SET_ASIDE, 0, 0, 500},
};

static const int32_t nights[MONTH_NIGHTS] = {KIT_THURSDAY, KIT_FRIDAY, KIT_SATURDAY, KIT_NEXT_THURSDAY};

static costs_book book;
static kit_night night;

static void write_line(const month_line *said) {
    uint32_t line = kit_line_of(&book, said->how, said->result);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .days = KIT_EVERY_DAY,
                                    .cents = said->cents, .estimated = said->about});
    for (uint8_t series = 1; said->people != 0 && series <= MONTH_NIGHTS; series++)
        (void)kit_usual(&book, line, series, said->people);
}

static void write_month(void) {
    kit_fresh(&book);
    for (uint32_t index = 0; index < MONTH_LINES; index++) write_line(&lines[index]);
}

static bool by_event(uint8_t how) {
    return how == MONEY_COSTS_PER_PERSON_EVENT || how == MONEY_COSTS_PER_HOUR;
}

static void take(month_sum *sum, uint32_t line, int32_t day) {
    const costs_line *kind = &book.line[line - 1];
    kit_spot spot = {line, day, by_event(kind->how) ? 1 : 0, 0};
    costs_source source = kit_source(&book, &night, &spot);
    if (source.from == COSTS_FROM_NOTHING) return;
    if (source.from == COSTS_FROM_UNKNOWN || !source.counted) sum->unsettled++;
    if (source.estimated) sum->about++;
    if (costs_below_result(kind)) sum->below += source.cents;
    if (!costs_below_result(kind)) sum->result += source.cents;
}

static void tonight(uint32_t index) {
    kit_night_clear(&night);
    kit_night_event(&night, 1, (uint8_t)(index + 1));
    night.around.door_known = true;
    night.around.door_net_cents = MONTH_DOOR;
}

static month_sum night_sum(uint32_t index) {
    month_sum sum = {.result = 0};
    tonight(index);
    for (uint32_t line = 1; line <= book.n_lines; line++)
        if (book.line[line - 1].how != MONEY_COSTS_PER_MONTH) take(&sum, line, nights[index]);
    return sum;
}

static month_sum monthly_sum(int32_t month) {
    month_sum sum = {.result = 0};
    kit_night_clear(&night);
    for (uint32_t line = 1; line <= book.n_lines; line++)
        if (book.line[line - 1].how == MONEY_COSTS_PER_MONTH) take(&sum, line, month);
    return sum;
}

static month_sum whole_month(void) {
    month_sum sum = monthly_sum(KIT_DECEMBER_FIRST);
    for (uint32_t index = 0; index < MONTH_NIGHTS; index++) {
        month_sum one = night_sum(index);
        sum.result += one.result;
        sum.below += one.below;
        sum.unsettled += one.unsettled;
        sum.about += one.about;
    }
    return sum;
}

static void t_the_facts_alone_give_every_night_and_the_month(ctest_t *test) {
    write_month();
    for (uint32_t index = 0; index < MONTH_NIGHTS; index++) {
        month_sum one = night_sum(index);
        CHECK_EQ_U64(test, one.unsettled, 0);
        CHECK(test, one.about != 0);
        CHECK_EQ_I64(test, one.result, 2200 + 7050 + 5000 + 5000 + 4000 + 600 + 10000 + 800 + 5000);
    }
    CHECK_EQ_U64(test, whole_month().unsettled, 0);
    CHECK_EQ_I64(test, whole_month().result, 231500 + 4 * 39650);
    CHECK_EQ_I64(test, whole_month().below, 0);
}

static uint32_t said_once(uint8_t how, uint8_t result, int64_t cents) {
    uint32_t line = kit_line_of(&book, how, result);
    int32_t day = how == MONEY_COSTS_PER_MONTH ? KIT_DECEMBER_FIRST : KIT_THURSDAY;
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = day, .cents = cents});
    return line;
}

static void t_what_comes_once_counts_and_an_investment_stands_below(ctest_t *test) {
    month_sum before;
    month_sum night_before;
    uint32_t once;
    write_month();
    before = whole_month();
    night_before = night_sum(0);
    once = said_once(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_ONCE, ONCE_MONTH);
    said_once(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_ONCE, ONCE_NIGHT);
    said_once(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT, INVESTED);
    CHECK_EQ_I64(test, whole_month().result - before.result, ONCE_MONTH + ONCE_NIGHT);
    CHECK_EQ_I64(test, whole_month().below, INVESTED);
    CHECK_EQ_I64(test, night_sum(0).result - night_before.result, ONCE_NIGHT);
    CHECK_EQ_I64(test, night_sum(1).below, 0);
    CHECK_EQ_I64(test, monthly_sum(KIT_JANUARY_FIRST).result, 231500);
    kit_night_clear(&night);
    for (uint32_t line = once; line <= book.n_lines; line++)
        CHECK_EQ_U64(test, kit_source(&book, &night, &(kit_spot){line, KIT_JANUARY_FIRST, 0, 0}).from, COSTS_FROM_NOTHING);
}

CTEST_SUITE("costs_month",
            {"the_facts_alone_give_every_night_and_the_month", t_the_facts_alone_give_every_night_and_the_month},
            {"what_comes_once_counts_and_an_investment_stands_below", t_what_comes_once_counts_and_an_investment_stands_below})
