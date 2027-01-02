#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

static costs_book book;

static money_costs_day_set mark(uint32_t fact, int32_t day, uint8_t state) {
    return (money_costs_day_set){.fact = fact, .person = 1, .day = day, .state = state};
}

static void t_day_stores_edges_and_replaces_in_place(ctest_t *test) {
    money_costs_day_set first = mark(1, MONEY_COSTS_DAYS_FIRST, MONEY_COSTS_DAY_IS_TILL);
    money_costs_day_set last = mark(2, MONEY_NIGHT_MAX, MONEY_COSTS_DAY_IS_NIGHT);
    money_costs_day_set flipped = mark(3, MONEY_COSTS_DAYS_FIRST, MONEY_COSTS_DAY_IS_NIGHT);
    money_costs_day_set again = mark(4, MONEY_COSTS_DAYS_FIRST, MONEY_COSTS_DAY_IS_TILL);
    kit_fresh(&book);
    CHECK_EQ_U64(test, costs_day_said(NULL, KIT_THURSDAY), 0);
    CHECK_EQ_U64(test, costs_day_said(&book, MONEY_COSTS_DAYS_FIRST - 1), 0);
    CHECK_EQ_U64(test, costs_day_said(&book, MONEY_COSTS_DAYS_FIRST + MONEY_COSTS_DAYS_MAX_OFFSET + 1), 0);
    costs_book_on_day_set(&book, &kit_head, &first);
    costs_book_on_day_set(&book, &kit_head, &last);
    CHECK_EQ_U64(test, costs_day_said(&book, MONEY_COSTS_DAYS_FIRST), MONEY_COSTS_DAY_IS_TILL);
    CHECK_EQ_U64(test, costs_day_said(&book, MONEY_NIGHT_MAX), MONEY_COSTS_DAY_IS_NIGHT);
    costs_book_on_day_set(&book, &kit_head, &flipped);
    CHECK_EQ_U64(test, book.n_days, 2);
    CHECK_EQ_U64(test, costs_day_said(&book, MONEY_COSTS_DAYS_FIRST), MONEY_COSTS_DAY_IS_NIGHT);
    costs_book_on_day_set(&book, &kit_head, &again);
    CHECK_EQ_U64(test, book.n_days, 2);
    CHECK_EQ_U64(test, book.last_fact, 4);
    CHECK_EQ_U64(test, costs_day_said(&book, MONEY_COSTS_DAYS_FIRST), MONEY_COSTS_DAY_IS_TILL);
    CHECK_EQ_U64(test, book.n_refused, 0);
}

static void t_day_refuses_bad_facts_and_reserved_bytes(ctest_t *test) {
    money_costs_day_set valid = mark(1, KIT_THURSDAY, MONEY_COSTS_DAY_IS_TILL);
    money_costs_day_set bad_fact = mark(1, KIT_FRIDAY, MONEY_COSTS_DAY_IS_TILL);
    money_costs_day_set over_fact = mark((uint32_t)MONEY_COSTS_FACT_MAX + 1u, KIT_FRIDAY, MONEY_COSTS_DAY_IS_TILL);
    money_costs_day_set low_day = mark(2, MONEY_COSTS_DAYS_FIRST - 1, MONEY_COSTS_DAY_IS_TILL);
    money_costs_day_set high_day = mark(2, MONEY_NIGHT_MAX + 1, MONEY_COSTS_DAY_IS_TILL);
    money_costs_day_set zero_state = mark(2, KIT_FRIDAY, 0);
    money_costs_day_set high_state = mark(2, KIT_FRIDAY, 3);
    money_costs_day_set dirty = mark(2, KIT_FRIDAY, MONEY_COSTS_DAY_IS_TILL);
    kit_fresh(&book);
    costs_book_on_day_set(&book, &kit_head, &valid);
    costs_book_on_day_set(&book, &kit_head, &bad_fact);
    costs_book_on_day_set(&book, &kit_head, &over_fact);
    costs_book_on_day_set(&book, &kit_head, &low_day);
    costs_book_on_day_set(&book, &kit_head, &high_day);
    costs_book_on_day_set(&book, &kit_head, &zero_state);
    costs_book_on_day_set(&book, &kit_head, &high_state);
    for (uint32_t byte = 0; byte < 3; byte++) {
        dirty = mark(2, KIT_FRIDAY, MONEY_COSTS_DAY_IS_TILL);
        dirty.reserved[byte] = 1;
        costs_book_on_day_set(&book, &kit_head, &dirty);
    }
    CHECK_EQ_U64(test, book.n_days, 1);
    CHECK_EQ_U64(test, book.last_fact, 1);
    CHECK_EQ_U64(test, book.n_refused, 9);
    CHECK_EQ_U64(test, costs_day_said(&book, KIT_FRIDAY), 0);
}

static void t_day_table_full_refuses_new_but_updates_existing(ctest_t *test) {
    money_costs_day_set extra;
    money_costs_day_set update;
    kit_fresh(&book);
    for (uint32_t index = 0; index < COSTS_DAYS_CAP; index++) {
        money_costs_day_set entry = mark(index + 1u, MONEY_COSTS_DAYS_FIRST + (int32_t)index, MONEY_COSTS_DAY_IS_TILL);
        costs_book_on_day_set(&book, &kit_head, &entry);
    }
    CHECK_EQ_U64(test, book.n_days, COSTS_DAYS_CAP);
    CHECK_EQ_U64(test, book.n_refused, 0);
    extra = mark(COSTS_DAYS_CAP + 1u, MONEY_COSTS_DAYS_FIRST + COSTS_DAYS_CAP, MONEY_COSTS_DAY_IS_TILL);
    costs_book_on_day_set(&book, &kit_head, &extra);
    CHECK_EQ_U64(test, book.n_days, COSTS_DAYS_CAP);
    CHECK_EQ_U64(test, book.last_fact, COSTS_DAYS_CAP);
    CHECK_EQ_U64(test, book.n_refused, 1);
    update = mark(COSTS_DAYS_CAP + 1u, MONEY_COSTS_DAYS_FIRST, MONEY_COSTS_DAY_IS_NIGHT);
    costs_book_on_day_set(&book, &kit_head, &update);
    CHECK_EQ_U64(test, book.n_days, COSTS_DAYS_CAP);
    CHECK_EQ_U64(test, book.last_fact, COSTS_DAYS_CAP + 1u);
    CHECK_EQ_U64(test, book.n_refused, 1);
    CHECK_EQ_U64(test, costs_day_said(&book, MONEY_COSTS_DAYS_FIRST), MONEY_COSTS_DAY_IS_NIGHT);
}

CTEST_SUITE("costs_day",
            {"day_stores_edges_and_replaces_in_place", t_day_stores_edges_and_replaces_in_place},
            {"day_refuses_bad_facts_and_reserved_bytes", t_day_refuses_bad_facts_and_reserved_bytes},
            {"day_table_full_refuses_new_but_updates_existing", t_day_table_full_refuses_new_but_updates_existing})
