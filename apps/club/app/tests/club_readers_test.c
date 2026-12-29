#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_trade.h"
#include "ctest/ctest.h"
#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/icash_seen/icash_seen.h"

enum { MONEY = 1 << CLUB_MONEY, TRADE = 1 << CLUB_TRADE, VENUE = 1 << CLUB_VENUE, ICASH_KINDS = 7, D1_KINDS = 13 };

typedef struct readers {
    uint16_t kind;
    uint16_t systems;
} readers;

static const readers icash_readers[ICASH_KINDS] = {
    {OUTSIDE_FOREIGN_POS_PUT_ITEM, MONEY | TRADE},
    {OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, MONEY | TRADE},
    {OUTSIDE_FOREIGN_POS_PUT_GROUP, MONEY},
    {OUTSIDE_FOREIGN_POS_PULL_COMPLETE, MONEY | TRADE},
    {OUTSIDE_FOREIGN_POS_PUT_CATEGORY, MONEY | TRADE},
    {OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, MONEY | TRADE},
    {OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, MONEY | TRADE},
};

static const readers d1_readers[D1_KINDS] = {
    {OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, VENUE},       {OUTSIDE_FOREIGN_CALENDAR_PUT_NAME, VENUE},
    {OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG, VENUE},        {OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, VENUE},
    {OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, VENUE},      {OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, VENUE},
    {OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, VENUE}, {OUTSIDE_FOREIGN_RESERVATIONS_PUT, VENUE},
    {OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED, VENUE}, {OUTSIDE_FOREIGN_RESERVATIONS_DROP, VENUE},
    {OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, VENUE},     {OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS, VENUE},
    {OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES, VENUE},
};

static uint16_t systems_reading(uint16_t kind) {
    unsigned systems = 0;
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->from == CLUB_OUTSIDE && route->from_kind == kind) systems |= 1u << route->into;
    }
    return (uint16_t)systems;
}

static void t_a_new_reader_of_the_icash_rows_needs_the_next_number(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_SEEN_READERS, 1);
    for (uint32_t index = 0; index < ICASH_KINDS; index++) {
        CHECK_EQ_U64(test, systems_reading(icash_readers[index].kind), icash_readers[index].systems);
    }
}

static void t_a_new_reader_of_the_website_rows_needs_the_next_number(ctest_t *test) {
    CHECK_EQ_U64(test, D1_SEEN_READERS, 1);
    for (uint32_t index = 0; index < D1_KINDS; index++) {
        CHECK_EQ_U64(test, systems_reading(d1_readers[index].kind), d1_readers[index].systems);
    }
}

CTEST_SUITE("club_readers",
            {"a_new_reader_of_the_icash_rows_needs_the_next_number",
             t_a_new_reader_of_the_icash_rows_needs_the_next_number},
            {"a_new_reader_of_the_website_rows_needs_the_next_number",
             t_a_new_reader_of_the_website_rows_needs_the_next_number})
