#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

enum { NIGHT = KIT_THURSDAY, OTHER_NIGHT = KIT_FRIDAY, MONTH = KIT_DECEMBER_FIRST, LOG_MOST = 24 };

typedef struct log_fact {
    uint16_t kind;
    money_costs_line_added line;
    money_costs_line_renamed renamed;
    money_costs_rate_set rate;
    money_costs_entry_set entry;
} log_fact;

static costs_book book;
static costs_book other;
static log_fact log_facts[LOG_MOST];
static uint32_t log_count;

static money_costs_entry_set entry_of(uint32_t fact, uint32_t line, int32_t day, int64_t cents) {
    return (money_costs_entry_set){.fact = fact, .line = line, .day = day, .amount_cents = cents,
                                   .state = MONEY_COSTS_ENTRY_REAL};
}

static money_costs_entry_set back_of(uint32_t fact, const money_costs_entry_set *named) {
    money_costs_entry_set said = entry_of(fact, named->line, named->day, 0);
    said.state = MONEY_COSTS_ENTRY_TAKEN_BACK;
    said.replaces = named->fact;
    said.part = named->part;
    memcpy(said.event, named->event, sizeof said.event);
    return said;
}

static void fold_entry(costs_book *into, const money_costs_entry_set *said) {
    costs_book_on_entry_set(into, &kit_head, said, (ev_bytes){.len = 0});
}

static bool refused_as(const money_costs_entry_set *said, uint8_t why) {
    uint32_t entries = book.n_entries;
    uint32_t refused = book.n_refused;
    if (costs_entry_refused(&book, said) != why) return false;
    fold_entry(&book, said);
    return book.n_entries == entries && book.n_refused == refused + 1u;
}

static void three_lines(void) {
    kit_fresh(&book);
    (void)kit_book_line(&book, MONEY_COSTS_PER_NIGHT);
    (void)kit_book_line(&book, MONEY_COSTS_PER_PERSON_EVENT);
    (void)kit_book_line(&book, MONEY_COSTS_PER_MONTH);
}

static void t_the_figures_are_bounded(ctest_t *test) {
    money_costs_entry_set said = entry_of(1, 1, NIGHT, 100);
    three_lines();
    said.line = 4;
    CHECK(test, refused_as(&said, COSTS_ENTRY_NO_LINE));
    said = entry_of(1, 1, NIGHT, (int64_t)MONEY_COSTS_CENTS_MAX + 1);
    CHECK(test, refused_as(&said, COSTS_ENTRY_BAD_FIGURES));
    said = entry_of(1, 1, NIGHT, 1);
    said.number = 4;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BAD_FIGURES));
    said = entry_of(1, 1, NIGHT, 1);
    said.paid = MONEY_COSTS_PAID_BANK + 1;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BAD_FIGURES));
    said = entry_of(1, 1, NIGHT, 1);
    said.state = 0;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BAD_FIGURES));
    said = entry_of(1, 1, NIGHT, 1);
    said.vat = MONEY_COSTS_VAT_MAX + 1;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BAD_FIGURES));
    said = entry_of(0, 1, NIGHT, 1);
    CHECK(test, refused_as(&said, COSTS_ENTRY_NOT_NUMBERED));
}

static void t_the_place_fits_the_line(ctest_t *test) {
    money_costs_entry_set said = entry_of(1, 1, MONEY_NIGHT_MAX + 1, 1);
    three_lines();
    CHECK(test, refused_as(&said, COSTS_ENTRY_BAD_DAY));
    said = entry_of(1, 2, NIGHT, 1);
    CHECK(test, refused_as(&said, COSTS_ENTRY_EVENT_MISSING));
    said = entry_of(1, 1, NIGHT, 1);
    kit_book_id(said.event, 7);
    CHECK(test, refused_as(&said, COSTS_ENTRY_EVENT_UNWANTED));
    said = entry_of(1, 3, MONTH + 1, 1);
    CHECK(test, refused_as(&said, COSTS_ENTRY_NOT_MONTH_START));
}

static void t_one_living_entry_a_place(ctest_t *test) {
    money_costs_entry_set first = entry_of(1, 1, NIGHT, 100);
    money_costs_entry_set other_place = entry_of(2, 1, OTHER_NIGHT, 200);
    money_costs_entry_set said = entry_of(3, 1, NIGHT, 300);
    three_lines();
    fold_entry(&book, &first);
    fold_entry(&book, &other_place);
    CHECK(test, refused_as(&said, COSTS_ENTRY_PLACE_TAKEN));
    said.replaces = 2;
    CHECK(test, refused_as(&said, COSTS_ENTRY_PLACE_TAKEN));
    said.replaces = 9;
    CHECK(test, refused_as(&said, COSTS_ENTRY_NOT_LIVING));
    said.replaces = 1;
    fold_entry(&book, &said);
    CHECK_EQ_U64(test, book.n_entries, 3);
    said = entry_of(4, 1, KIT_SATURDAY, 1);
    said.replaces = 1;
    CHECK(test, refused_as(&said, COSTS_ENTRY_NOT_LIVING));
    said.line = 3;
    said.day = MONTH;
    said.replaces = 3;
    CHECK(test, refused_as(&said, COSTS_ENTRY_NOT_LIVING));
}

static void t_a_taking_back_stands_where_its_entry_stands(ctest_t *test) {
    money_costs_entry_set first = entry_of(1, 1, NIGHT, 100);
    money_costs_entry_set said = back_of(2, &first);
    three_lines();
    fold_entry(&book, &first);
    said.amount_cents = 1;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BACK_WITH_FIGURES));
    said = back_of(2, &first);
    said.replaces = 0;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BACK_WITH_FIGURES));
    said = back_of(2, &first);
    said.day = OTHER_NIGHT;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BACK_ELSEWHERE));
    said = back_of(2, &first);
    said.part = 1;
    CHECK(test, refused_as(&said, COSTS_ENTRY_BACK_ELSEWHERE));
    said = back_of(2, &first);
    fold_entry(&book, &said);
    CHECK_EQ_U64(test, book.n_entries, 2);
    said = back_of(3, &said);
    CHECK(test, refused_as(&said, COSTS_ENTRY_NOT_LIVING));
    said = entry_of(3, 1, NIGHT, 5);
    said.replaces = 2;
    CHECK(test, refused_as(&said, COSTS_ENTRY_NOT_LIVING));
    said.replaces = 0;
    fold_entry(&book, &said);
    CHECK_EQ_U64(test, book.n_entries, 3);
}

static void t_a_bill_and_a_full_book_refuse(ctest_t *test) {
    money_costs_bill_row row = kit_book_row(NIGHT, 0, 0, 100);
    money_costs_entry_set said = entry_of(1, 1, NIGHT, 5);
    three_lines();
    (void)kit_book_bill(&book, 1, &row, 1);
    CHECK(test, refused_as(&said, COSTS_ENTRY_BILLED));
    three_lines();
    book.n_entries = COSTS_ENTRIES_CAP;
    CHECK(test, refused_as(&said, COSTS_ENTRY_FULL));
}

static log_fact *logged(uint16_t kind) {
    log_fact *fact = &log_facts[log_count < LOG_MOST ? log_count : LOG_MOST - 1];
    log_count++;
    memset(fact, 0, sizeof *fact);
    fact->kind = kind;
    return fact;
}

static const ev_bytes log_name = {.bytes = (const unsigned char *)"Lamp keeper", .len = KIT_NAME_BYTES};

static void play_one(costs_book *into, const log_fact *fact, bool older) {
    if (fact->kind == MONEY_COSTS_LINE_ADDED) costs_book_on_line_added(into, &kit_head, &fact->line, log_name);
    if (fact->kind == MONEY_COSTS_LINE_RENAMED) costs_book_on_line_renamed(into, &kit_head, &fact->renamed, log_name);
    if (fact->kind == MONEY_COSTS_RATE_SET)
        costs_book_on_rate_set(into, &kit_head, &fact->rate, (ev_bytes){.len = 0});
    if (fact->kind == MONEY_COSTS_ENTRY_SET && !older) fold_entry(into, &fact->entry);
}

static void replay(costs_book *into, bool older) {
    kit_fresh(into);
    for (uint32_t index = 0; index < log_count; index++) play_one(into, &log_facts[index], older);
}

static void write_line(uint32_t fact, uint32_t line) {
    logged(MONEY_COSTS_LINE_ADDED)->line = (money_costs_line_added){
        .fact = fact, .line = line, .how = MONEY_COSTS_PER_NIGHT, .result = MONEY_COSTS_IS_COST,
        .name_bytes = KIT_NAME_BYTES};
}

static void write_rate(uint32_t fact, int64_t cents) {
    log_fact *said = logged(MONEY_COSTS_RATE_SET);
    said->rate = (money_costs_rate_set){.fact = fact, .line = 1, .since_day = KIT_NOVEMBER_THURSDAY,
                                        .amount_days = KIT_EVERY_DAY, .state = MONEY_COSTS_RATE_IS_SET};
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) said->rate.amounts[day] = cents;
}

static void write_entry(money_costs_entry_set said) {
    logged(MONEY_COSTS_ENTRY_SET)->entry = said;
}

static void before_going_back(void) {
    money_costs_entry_set said = entry_of(1, 1, NIGHT, 1500);
    log_count = 0;
    write_line(1, 1);
    write_rate(2, 1000);
    write_entry(said);
    said = entry_of(2, 1, NIGHT, 1600);
    said.replaces = 1;
    write_entry(said);
    write_entry(back_of(3, &said));
    said = entry_of(4, 1, NIGHT, 900);
    said.part = 1;
    write_entry(said);
    write_entry(entry_of(5, 1, NIGHT, 700));
    said = entry_of(6, 1, OTHER_NIGHT, 800);
    said.replaces = 5;
    write_entry(said);
}

static void on_the_older_program(void) {
    replay(&book, true);
    write_rate(book.last_fact + 1u, 1200);
    write_line(book.last_fact + 2u, 2);
    logged(MONEY_COSTS_LINE_RENAMED)->renamed =
        (money_costs_line_renamed){.fact = book.last_fact + 3u, .line = 1, .name_bytes = KIT_NAME_BYTES};
}

static int64_t cents_of(const costs_book *from, int32_t day, uint8_t part) {
    costs_place place = {.line = 1, .day = day, .part = part};
    costs_around around = {.n_events = 0};
    return costs_source_of(from, &place, &around).cents;
}

static uint8_t from_of(const costs_book *from, int32_t day, uint8_t part) {
    costs_place place = {.line = 1, .day = day, .part = part};
    costs_around around = {.n_events = 0};
    return costs_source_of(from, &place, &around).from;
}

static void t_the_way_back_and_forward_loses_nothing(ctest_t *test) {
    before_going_back();
    on_the_older_program();
    CHECK_EQ_U64(test, book.n_entries, 0);
    replay(&book, false);
    CHECK_EQ_U64(test, book.n_refused, 0);
    CHECK_EQ_U64(test, book.n_entries, 6);
    CHECK_EQ_U64(test, book.n_rates, 2);
    CHECK_EQ_U64(test, book.n_lines, 2);
    CHECK_EQ_U64(test, book.last_fact, 5);
    CHECK_EQ_U64(test, costs_entry_last(&book), 6);
    CHECK_EQ_U64(test, from_of(&book, NIGHT, 0), COSTS_FROM_UNKNOWN);
    CHECK_EQ_I64(test, cents_of(&book, NIGHT, 1), 900);
    CHECK_EQ_I64(test, cents_of(&book, OTHER_NIGHT, 0), 800);
    write_entry(back_of(7, &book.entry[5].said));
    replay(&book, false);
    CHECK_EQ_U64(test, book.n_refused, 0);
    CHECK_EQ_I64(test, cents_of(&book, OTHER_NIGHT, 0), 1200);
    replay(&other, false);
    CHECK(test, memcmp(&book, &other, sizeof book) == 0);
}

CTEST_SUITE("costs_entry", {"the_figures_are_bounded", t_the_figures_are_bounded},
            {"the_place_fits_the_line", t_the_place_fits_the_line},
            {"one_living_entry_a_place", t_one_living_entry_a_place},
            {"a_taking_back_stands_where_its_entry_stands", t_a_taking_back_stands_where_its_entry_stands},
            {"a_bill_and_a_full_book_refuse", t_a_bill_and_a_full_book_refuse},
            {"the_way_back_and_forward_loses_nothing", t_the_way_back_and_forward_loses_nothing})
