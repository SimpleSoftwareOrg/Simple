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

static uint32_t put_many(uint32_t count, const char *text) {
    uint32_t taken = 0;
    for (uint32_t name = 0; name < count; name++) taken += put(name, text) ? 1u : 0u;
    return taken;
}

static const char *longest(void) {
    static char text[SCREENBOOK_TEXT_BYTES + 1];
    memset(text, 'x', SCREENBOOK_TEXT_BYTES);
    return text;
}

static bool drop_earlier(uint32_t name, uint32_t number) {
    return shelf_forget(SCREENBOOK_BLOCK, numbered(name), number);
}

static bool shows(uint32_t name, const char *text) {
    return shelf_shows(SCREENBOOK_BLOCK, numbered(name), text);
}

static void t_the_oldest_try_makes_room(ctest_t *test) {
    CHECK(test, shelf_open());
    for (uint32_t number = 1; number <= SCREENBOOK_TRIES; number++) CHECK_EQ_U64(test, shelf_try(SCREENBOOK_PAGE, "month", "x"), number);
    CHECK(test, holds(1));
    CHECK_EQ_U64(test, screenbook_try_that_leaves(shelf_book()), 1);
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_PAGE, "month", "x"), SCREENBOOK_TRIES + 1);
    CHECK(test, !holds(1) && holds(2) && holds(SCREENBOOK_TRIES + 1));
}

static void t_128_documents_with_three_versions_before(ctest_t *test) {
    CHECK(test, shelf_open());
    for (uint32_t round = 0; round < 4; round++) CHECK_EQ_U64(test, put_many(SCREENBOOK_DOCUMENTS, round == 3 ? "last" : "early"), SCREENBOOK_DOCUMENTS);
    for (uint32_t name = 0; name < SCREENBOOK_DOCUMENTS; name++) CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(name), "last"));
    for (uint32_t number = 1; number <= 4 * SCREENBOOK_DOCUMENTS; number++) CHECK(test, holds(number));
    CHECK(test, shelf_same_again());
}

static void t_a_full_store_refuses_and_throws_nothing_away(ctest_t *test) {
    const uint32_t most = SCREENBOOK_STORE_BYTES / SCREENBOOK_TEXT_BYTES;
    CHECK(test, shelf_open());
    CHECK(test, put(1, "one"));
    CHECK(test, put(1, "two"));
    CHECK_EQ_U64(test, put_many(SCREENBOOK_DOCUMENTS, longest()), most - 1);
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, numbered(1), longest()), 0);
    CHECK(test, holds(1));
    CHECK(test, holds(2));
    CHECK(test, shows(1, longest()));
}

static void t_a_full_store_takes_again_what_has_room(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK_EQ_U64(test, put_many(SCREENBOOK_DOCUMENTS - 1, longest()), SCREENBOOK_DOCUMENTS - 1);
    CHECK(test, put(1, "a small one still goes in"));
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, numbered(2), longest()), 0);
    CHECK(test, drop_earlier(1, 2));
    CHECK(test, !holds(2));
    CHECK(test, put(1, longest()));
    CHECK(test, shelf_same_again());
}

static void t_an_earlier_version_leaves_when_told(ctest_t *test) {
    static const char *const texts[] = {"first", "second one", "3"};
    CHECK(test, shelf_open());
    for (uint32_t round = 0; round < 3; round++) CHECK(test, put(1, texts[round]));
    CHECK(test, put(2, "other"));
    CHECK(test, drop_earlier(1, 1));
    CHECK(test, !drop_earlier(1, 1));
    CHECK(test, shows(2, "other"));
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, numbered(1), 2));
    CHECK(test, shows(1, "second one"));
    CHECK_EQ_U64(test, shelf_book()->store_used, strlen("second one") + strlen("3") + strlen("other"));
}

static void t_what_stands_or_is_another_ones_does_not_leave(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK(test, put(1, "one"));
    CHECK(test, put(1, "two"));
    CHECK(test, put(2, "other"));
    CHECK(test, !drop_earlier(1, 2));
    CHECK(test, !drop_earlier(2, 1));
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, numbered(1), "a try"), 4);
    CHECK(test, !drop_earlier(1, 4));
    CHECK(test, holds(1));
}

static void t_a_place_is_free_only_when_nothing_is_kept_in_it(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK_EQ_U64(test, put_many(SCREENBOOK_DOCUMENTS, "text"), SCREENBOOK_DOCUMENTS);
    CHECK(test, !put(900, "text"));
    CHECK(test, shelf_take_out(SCREENBOOK_BLOCK, numbered(3)));
    CHECK(test, !put(900, "text"));
    CHECK(test, holds(4) && drop_earlier(3, 4));
    CHECK(test, put(900, "text"));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(900), "text"));
}

static void t_the_oldest_ones_are_named(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK(test, put(1, "one"));
    CHECK_EQ_U64(test, screenbook_oldest_in_wait(shelf_book(), 0), 0);
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, numbered(1), "a try"), 2);
    CHECK(test, put(1, "two"));
    CHECK_EQ_U64(test, screenbook_oldest_in_wait(shelf_book(), 0), 1);
    CHECK_EQ_U64(test, screenbook_oldest_in_wait(shelf_book(), 1), 2);
    CHECK_EQ_U64(test, screenbook_oldest_in_wait(shelf_book(), 2), 0);
}

static void t_the_largest_document_goes_in_whole(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK(test, put(1, longest()));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, numbered(1), longest()));
}

CTEST_SUITE("screenbook_room", {"the_oldest_try_makes_room", t_the_oldest_try_makes_room},
            {"128_documents_with_three_versions_before", t_128_documents_with_three_versions_before},
            {"a_full_store_refuses_and_throws_nothing_away", t_a_full_store_refuses_and_throws_nothing_away},
            {"a_full_store_takes_again_what_has_room", t_a_full_store_takes_again_what_has_room},
            {"what_stands_or_is_another_ones_does_not_leave", t_what_stands_or_is_another_ones_does_not_leave},
            {"an_earlier_version_leaves_when_told", t_an_earlier_version_leaves_when_told},
            {"a_place_is_free_only_when_nothing_is_kept_in_it", t_a_place_is_free_only_when_nothing_is_kept_in_it},
            {"the_oldest_ones_are_named", t_the_oldest_ones_are_named},
            {"the_largest_document_goes_in_whole", t_the_largest_document_goes_in_whole})
