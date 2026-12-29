#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/screenbook/tests/screenbook_shelf.h"

enum { NAME_ROOM = 16 };

static const char *numbered(uint32_t number) {
    static char name[NAME_ROOM];
    (void)snprintf(name, sizeof name, "page_%u", (unsigned)number);
    return name;
}

static bool holds(uint32_t number) {
    screenbook_found found;
    return screenbook_a_version(shelf_book(), number, &found);
}

static bool put(uint32_t name, const char *text) {
    uint32_t number = shelf_try(SCREENBOOK_BLOCK, numbered(name), text);
    return number != 0 && shelf_keep(SCREENBOOK_BLOCK, numbered(name), number);
}

static uint32_t held_among(uint32_t first, uint32_t last) {
    uint32_t held = 0;
    for (uint32_t number = first; number <= last; number++) held += holds(number) ? 1u : 0u;
    return held;
}

static uint32_t put_many(uint32_t count, bool same) {
    uint32_t taken = 0;
    for (uint32_t name = 0; name < count; name++) taken += put(same ? 1 : name, "text") ? 1u : 0u;
    return taken;
}

static void t_the_oldest_try_makes_room(ctest_t *test) {
    CHECK(test, shelf_open());
    for (uint32_t number = 1; number <= SCREENBOOK_TRIES; number++) CHECK_EQ_U64(test, shelf_try(SCREENBOOK_PAGE, "month", "x"), number);
    CHECK(test, holds(1));
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_PAGE, "month", "x"), SCREENBOOK_TRIES + 1);
    CHECK(test, !holds(1) && holds(2) && holds(SCREENBOOK_TRIES + 1));
}

static void t_every_document_keeps_what_stands_when_all_is_full(ctest_t *test) {
    CHECK(test, shelf_open());
    for (uint32_t round = 0; round < 3; round++) {
        for (uint32_t name = 0; name < SCREENBOOK_DOCUMENTS; name++) CHECK(test, put(name, round == 2 ? "last" : "early"));
    }
    for (uint32_t name = 0; name < SCREENBOOK_DOCUMENTS; name++) CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(name), "last"));
    CHECK(test, shelf_same_again());
}

static void t_the_busiest_document_gives_its_oldest(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK(test, put(0, "one"));
    CHECK(test, put(0, "two"));
    CHECK_EQ_U64(test, put_many(SCREENBOOK_VERSIONS - 2, true), SCREENBOOK_VERSIONS - 2);
    CHECK_EQ_U64(test, held_among(1, 4), 4);
    CHECK(test, put(1, "busy"));
    CHECK(test, !holds(3));
    CHECK_EQ_U64(test, held_among(1, 4), 3);
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(0), "two"));
}

static void t_a_full_book_takes_the_place_of_one_out_of_use(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK_EQ_U64(test, put_many(SCREENBOOK_DOCUMENTS, false), SCREENBOOK_DOCUMENTS);
    CHECK(test, !put(900, "text"));
    CHECK(test, shelf_take_out(SCREENBOOK_BLOCK, numbered(7)));
    CHECK(test, shelf_take_out(SCREENBOOK_BLOCK, numbered(3)));
    CHECK(test, put(900, "text"));
    CHECK(test, !holds(8));
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, numbered(3), 4));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(900), "text"));
}

static void t_the_largest_document_goes_in_whole(ctest_t *test) {
    static char text[SCREENBOOK_TEXT_BYTES + 1];
    memset(text, 'x', SCREENBOOK_TEXT_BYTES);
    CHECK(test, shelf_open());
    CHECK(test, put(1, text));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(1), text));
}

CTEST_SUITE("screenbook_room",
            {"the_oldest_try_makes_room", t_the_oldest_try_makes_room},
            {"every_document_keeps_what_stands_when_all_is_full", t_every_document_keeps_what_stands_when_all_is_full},
            {"the_busiest_document_gives_its_oldest", t_the_busiest_document_gives_its_oldest},
            {"a_full_book_takes_the_place_of_one_out_of_use", t_a_full_book_takes_the_place_of_one_out_of_use},
            {"the_largest_document_goes_in_whole", t_the_largest_document_goes_in_whole})
