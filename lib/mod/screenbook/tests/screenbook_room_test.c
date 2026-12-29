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
    CHECK(test, put(0, "one") && put(0, "two"));
    for (uint32_t round = 0; round < SCREENBOOK_VERSIONS - 2; round++) CHECK(test, put(1, "busy"));
    CHECK(test, holds(1) && holds(3));
    CHECK(test, put(1, "busy"));
    CHECK(test, holds(1) && holds(2) && !holds(3) && holds(4));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(0), "two"));
}

static void t_a_full_book_takes_the_place_of_one_out_of_use(ctest_t *test) {
    CHECK(test, shelf_open());
    for (uint32_t name = 0; name < SCREENBOOK_DOCUMENTS; name++) CHECK(test, put(name, "text"));
    CHECK(test, !put(900, "text"));
    CHECK(test, shelf_take_out(SCREENBOOK_BLOCK, numbered(7)));
    CHECK(test, shelf_take_out(SCREENBOOK_BLOCK, numbered(3)));
    CHECK(test, put(900, "text"));
    CHECK(test, !holds(8) && holds(4));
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
