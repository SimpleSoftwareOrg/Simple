#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/venue/people/catalog/people_areas.h"

enum { AREAS = 8, NUMBERS = 12, NEEDED = 2 };

typedef struct area_want {
    const char *name;
    const char *says;
} area_want;

static const area_want wanted[AREAS] = {
    {"guests", "Bookings: name, party, time, table"},
    {"contacts", "Phone, e-mail and notes of guests"},
    {"roster", "Who works when"},
    {"pay", "Pay, contracts, labour cost"},
    {"night", "Takings, cash book and sales of a night, with advances paid to staff"},
    {"bank", "Bank, payment requests, invoices, books, month end"},
    {"stock", "Suppliers, orders, what was used; tells roughly what was sold"},
    {"till", "Count and pay out at closing, without expected sums"},
};

static const may_areas *areas_in_force(void) {
    static may_area rows[AREAS];
    static may_areas areas;
    for (size_t index = 0; index < AREAS && index < people_areas.count; index++) {
        rows[index] = people_areas.rows[index];
        rows[index].armed = 1;
    }
    areas = (may_areas){.rows = rows, .count = AREAS};
    return &areas;
}

static may_person area_person(uint16_t area, uint8_t level) {
    may_person person = {.person = 4, .flags = MAY_IS_ACTIVE, .count = 1};
    person.rights[0] = (may_right){.area = area, .level = level};
    return person;
}

static void area_row(uint16_t held, uint8_t has, uint8_t asked, char *got) {
    may_person person = area_person(held, has);
    may_asking asking = {.person = &person, .now_s = 1000, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    for (uint16_t area = 1; area <= NUMBERS; area++) got[area - 1] = may_holds(areas_in_force(), &asking, area, asked) ? 'y' : '.';
}

static void t_the_eight_numbers_names_and_sentences(ctest_t *test) {
    CHECK_EQ_U64(test, people_areas.count, 8);
    for (size_t index = 0; index < AREAS && index < people_areas.count; index++) {
        const may_area *row = &people_areas.rows[index];
        CHECK_EQ_U64(test, row->number, index + 1);
        CHECK_EQ_STR(test, row->name, wanted[index].name);
        CHECK_EQ_STR(test, row->says, wanted[index].says);
        CHECK(test, strlen(row->name) >= 3 && strlen(row->name) <= 12);
        CHECK(test, strlen(row->says) <= 80);
    }
}

static void t_the_constants_are_these_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, PEOPLE_AREA_GUESTS, 1);
    CHECK_EQ_I64(test, PEOPLE_AREA_CONTACTS, 2);
    CHECK_EQ_I64(test, PEOPLE_AREA_ROSTER, 3);
    CHECK_EQ_I64(test, PEOPLE_AREA_PAY, 4);
    CHECK_EQ_I64(test, PEOPLE_AREA_NIGHT, 5);
    CHECK_EQ_I64(test, PEOPLE_AREA_BANK, 6);
    CHECK_EQ_I64(test, PEOPLE_AREA_STOCK, 7);
    CHECK_EQ_I64(test, PEOPLE_AREA_TILL, 8);
    CHECK_EQ_I64(test, PEOPLE_AREA_SELL_KEPT, 9);
    CHECK_EQ_I64(test, PEOPLE_AREA_CORRECT_KEPT, 10);
}

static void t_the_list_of_areas_in_force(ctest_t *test) {
    char got[AREAS + 1] = {0};
    for (size_t index = 0; index < AREAS && index < people_areas.count; index++) got[index] = people_areas.rows[index].armed == 0 ? '0' : '1';
    CHECK_EQ_STR(test, got, "00000000");
}

static void t_the_refusals_name_the_right(ctest_t *test) {
    for (size_t index = 0; index < AREAS && index < people_areas.count; index++) {
        char want[128] = {0};
        const char *name = wanted[index].name;
        CHECK(test, snprintf(want, sizeof want, "Refused: this is for people with the right \"%s\". Ask an owner.", name) > 0);
        CHECK_EQ_STR(test, people_areas.rows[index].no_see, want);
        int length = snprintf(want, sizeof want, "Refused: changing this needs the right \"%s\" to change. Nothing changed. Ask an owner.", name);
        CHECK(test, length > 0 && length < 128);
        CHECK_EQ_STR(test, people_areas.rows[index].no_change, want);
    }
}

static void t_one_area_gives_no_other(ctest_t *test) {
    for (uint16_t held = 1; held <= NUMBERS; held++) {
        char want[NUMBERS + 1] = "............";
        char got[NUMBERS + 1] = {0};
        area_row(held, 1, 2, got);
        CHECK_EQ_STR(test, got, "............");
        if (held <= 8) want[held - 1] = 'y';
        area_row(held, 1, 1, got);
        CHECK_EQ_STR(test, got, want);
        area_row(held, 2, 1, got);
        CHECK_EQ_STR(test, got, want);
        area_row(held, 2, 2, got);
        CHECK_EQ_STR(test, got, want);
    }
}

static void check_kept(ctest_t *test, const may_areas *areas, uint8_t door) {
    may_person owner = {.person = 4, .flags = MAY_IS_OWNER | MAY_IS_ACTIVE};
    may_asking asking = {.person = &owner, .now_s = 1000, .caller = CALL_CALLER_PERSON, .door = door};
    for (uint16_t area = 9; area <= 10; area++) {
        CHECK(test, may_area_of(areas, area) == NULL);
        CHECK(test, !may_holds(areas, &asking, area, 1));
        CHECK(test, !may_holds(areas, &asking, area, 2));
    }
}

static void t_9_and_10_are_kept_and_refused_to_an_owner(ctest_t *test) {
    for (uint8_t door = 1; door <= 2; door++) {
        check_kept(test, &people_areas, door);
        check_kept(test, areas_in_force(), door);
    }
    CHECK(test, may_area_named(&people_areas, core_str_from_cstr("sell")) == NULL);
    CHECK(test, may_area_named(&people_areas, core_str_from_cstr("correct")) == NULL);
    CHECK(test, may_area_named(&people_areas, core_str_from_cstr("till")) == &people_areas.rows[7]);
}

static void t_a_right_to_9_or_10_cannot_be_stored(ctest_t *test) {
    static may_people people;
    for (uint16_t area = 1; area <= NUMBERS; area++) {
        may_person person = area_person(area, 2);
        CHECK_EQ_I64(test, may_people_put(&people_areas, &people, &person), area <= 8);
    }
    CHECK_EQ_U64(test, people.ignored, 4);
}

static void t_the_table_is_sound(ctest_t *test) {
    static const may_need rows[NEEDED] = {
        {.action = "cash.void", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1, .term = {{PEOPLE_AREA_NIGHT, MAY_CHANGE, 0}}},
        {.action = "cash.steps", .kind = MAY_AREA, .rule = MAY_ANY, .term = {{PEOPLE_AREA_NIGHT, MAY_SEE, 0}, {PEOPLE_AREA_TILL, MAY_SEE, 0}}},
    };
    const may_need *parts[] = {rows};
    size_t counts[] = {NEEDED};
    may_needs needs = {.parts = parts, .part_counts = counts, .part_count = 1, .areas = &people_areas};
    const char *problem = NULL;
    CHECK(test, may_needs_sound(&needs, &problem));
    CHECK_EQ_STR(test, problem, "");
}

static void t_stock_and_till_tell_more_together(ctest_t *test) {
    CHECK_EQ_U64(test, people_pairs_that_tell.count, 1);
    CHECK_EQ_U64(test, people_pairs_that_tell.rows[0].first, 7);
    CHECK_EQ_U64(test, people_pairs_that_tell.rows[0].second, 8);
    CHECK_EQ_STR(test, people_pairs_that_tell.rows[0].says,
                 "Stock shows roughly what the bar sold, so with till the cash count is no longer blind.");
}

static void t_the_filling_window_is_closed(ctest_t *test) {
    CHECK_EQ_I64(test, PEOPLE_FILL_FROM_S, 0);
    CHECK_EQ_I64(test, PEOPLE_FILL_UNTIL_S, 0);
    CHECK_EQ_I64(test, PEOPLE_FILL_MOST_S, 43200);
}

CTEST_SUITE("people_areas",
    { "the_eight_numbers_names_and_sentences", t_the_eight_numbers_names_and_sentences },
    { "the_constants_are_these_numbers", t_the_constants_are_these_numbers },
    { "the_list_of_areas_in_force", t_the_list_of_areas_in_force },
    { "the_refusals_name_the_right", t_the_refusals_name_the_right },
    { "one_area_gives_no_other", t_one_area_gives_no_other },
    { "9_and_10_are_kept_and_refused_to_an_owner", t_9_and_10_are_kept_and_refused_to_an_owner },
    { "a_right_to_9_or_10_cannot_be_stored", t_a_right_to_9_or_10_cannot_be_stored },
    { "the_table_is_sound", t_the_table_is_sound },
    { "stock_and_till_tell_more_together", t_stock_and_till_tell_more_together },
    { "the_filling_window_is_closed", t_the_filling_window_is_closed })
