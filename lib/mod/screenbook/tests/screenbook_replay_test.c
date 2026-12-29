#include "ctest/ctest.h"
#include "lib/mod/screenbook/tests/screenbook_shelf.h"

static void t_every_kind_replays_to_the_same_bytes(ctest_t *test) {
    CHECK(test, shelf_open());
    uint32_t thrown = shelf_try(SCREENBOOK_PAGE, "nights", "thrown away");
    screenbook_dropped event = {.number = thrown, .person = SHELF_HELPER, .kind = SCREENBOOK_PAGE, .by = SCREENBOOK_BY_HAND,
                                .what = SCREENBOOK_DROPPED_TRY};
    CHECK(test, shelf_dropped(&event, &(shelf_words){"nights", "a mistake", NULL}));
    CHECK(test, shelf_keep(SCREENBOOK_PAGE, "nights", shelf_try(SCREENBOOK_PAGE, "nights", "one")));
    CHECK(test, shelf_keep(SCREENBOOK_PAGE, "nights", shelf_try(SCREENBOOK_PAGE, "nights", "two")));
    CHECK(test, shelf_keep(SCREENBOOK_PAGE, "nights", 2));
    CHECK(test, shelf_take_out(SCREENBOOK_PAGE, "nights"));
    CHECK(test, shelf_keep(SCREENBOOK_PAGE, "nights", 3));
    CHECK(test, !shelf_dropped(&event, &(shelf_words){"nights", "twice", NULL}));
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, "month", "waits"), 4);
    CHECK(test, shelf_same_again());
    CHECK(test, shelf_shows(SCREENBOOK_PAGE, "nights", "two"));
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 5);
    CHECK_EQ_U64(test, shelf_book()->refused, 1);
}

static void t_a_kept_document_needs_no_try_before_it(ctest_t *test) {
    screenbook_kept event = {.number = 40, .made_from = 31, .person = SHELF_OWNER, .kind = SCREENBOOK_BLOCK, .by = SCREENBOOK_BY_AGENT,
                             .how = SCREENBOOK_KEPT_TRY};
    CHECK(test, shelf_open());
    CHECK(test, shelf_kept(&event, &(shelf_words){"month", "its try is long gone", "whole"}));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, "month", "whole"));
    CHECK_EQ_U64(test, screenbook_next_number(shelf_book()), 41);
    CHECK(test, shelf_same_again());
}

CTEST_SUITE("screenbook_replay",
            {"every_kind_replays_to_the_same_bytes", t_every_kind_replays_to_the_same_bytes},
            {"a_kept_document_needs_no_try_before_it", t_a_kept_document_needs_no_try_before_it})
