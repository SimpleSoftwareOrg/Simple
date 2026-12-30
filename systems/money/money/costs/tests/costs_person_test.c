#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

static costs_book book;
static kit_night night;

static uint32_t new_line(uint8_t how) {
    uint32_t line;
    kit_fresh(&book);
    kit_night_clear(&night);
    kit_night_event(&night, 1, 5);
    line = kit_book_line(&book, how);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_NOVEMBER_FIRST, .days = KIT_EVERY_DAY, .cents = 1000});
    (void)kit_book_position(&book, line, KIT_NOVEMBER_FIRST, MONEY_COSTS_POSITION_IS_SET);
    return line;
}

static money_costs_person_set covered(uint32_t whom, int32_t since) {
    return (money_costs_person_set){.since_day = since, .whom = whom, .state = MONEY_COSTS_PERSON_IS_COVERED};
}

static uint32_t say(money_costs_person_set fact) {
    fact.fact = book.last_fact + 1;
    costs_book_on_person_set(&book, &kit_head, &fact);
    return fact.fact;
}

static costs_source source_on(uint32_t line, int32_t day) {
    return kit_source(&book, &night, &(kit_spot){line, day, 0, 0});
}

static void t_the_hours_of_a_monthly_pay_are_left_out_first(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_HOUR);
    kit_night_shift(&night, 1, 9, -1);
    kit_night_shift(&night, 1, 10, 6000);
    night.shifts[0].quarters = 0;
    (void)say(covered(9, KIT_DECEMBER_FIRST));
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_SHIFTS);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 6000);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).number, 24);
}

static void t_only_such_people_cost_a_real_nothing(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    costs_source source;
    (void)kit_usual(&book, line, 5, 3);
    kit_night_shift(&night, 1, 9, 4000);
    (void)say(covered(9, KIT_DECEMBER_FIRST));
    source = source_on(line, KIT_THURSDAY);
    CHECK_EQ_U64(test, source.from, COSTS_FROM_SHIFTS);
    CHECK_EQ_I64(test, source.cents, 0);
    CHECK(test, source.counted);
    CHECK(test, !source.estimated);
}

static void t_a_correction_takes_the_older_fact_away_for_all_days(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    money_costs_person_set later = covered(9, KIT_JANUARY_FIRST);
    kit_night_shift(&night, 1, 9, 4000);
    later.replaces = say(covered(9, KIT_DECEMBER_FIRST));
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 0);
    (void)say(later);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1000);
    CHECK_EQ_I64(test, source_on(line, KIT_JANUARY_FIRST).cents, 0);
}

static void t_the_newest_day_holds(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    money_costs_person_set back = covered(9, KIT_DECEMBER_FIRST);
    kit_night_shift(&night, 1, 9, 4000);
    back.state = MONEY_COSTS_PERSON_COUNTS_AGAIN;
    (void)say(back);
    (void)say(covered(9, KIT_NOVEMBER_FIRST));
    CHECK_EQ_I64(test, source_on(line, KIT_NOVEMBER_THURSDAY).cents, 0);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1000);
}

static void t_a_line_per_night_is_not_changed(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    kit_night_shift(&night, 1, 9, 4000);
    (void)say(covered(9, KIT_DECEMBER_FIRST));
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1000);
}

static void t_the_fold_refuses_what_does_not_fit(ctest_t *test) {
    money_costs_person_set fact = covered(9, KIT_DECEMBER_FIRST);
    money_costs_person_set other = covered(10, KIT_DECEMBER_FIRST);
    (void)new_line(MONEY_COSTS_PER_NIGHT);
    other.replaces = say(fact);
    (void)say(other);
    fact.line = 1;
    (void)say(fact);
    (void)say(covered(0, KIT_DECEMBER_FIRST));
    CHECK_EQ_U64(test, book.n_salaried, 1);
    CHECK_EQ_U64(test, book.n_refused, 3);
    for (uint32_t index = 0; index < COSTS_SALARIED_CAP; index++) (void)say(covered(index + 20u, KIT_DECEMBER_FIRST));
    CHECK_EQ_U64(test, book.n_salaried, COSTS_SALARIED_CAP);
    CHECK_EQ_U64(test, book.n_refused, 4);
}

CTEST_SUITE("costs_person", {"hours_are_left_out_first", t_the_hours_of_a_monthly_pay_are_left_out_first},
            {"only_such_people_cost_nothing", t_only_such_people_cost_a_real_nothing},
            {"a_correction_takes_all_days", t_a_correction_takes_the_older_fact_away_for_all_days},
            {"the_newest_day_holds", t_the_newest_day_holds}, {"a_line_per_night_stays", t_a_line_per_night_is_not_changed},
            {"the_fold_refuses", t_the_fold_refuses_what_does_not_fit})
