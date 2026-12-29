#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/screenbook/tests/screenbook_shelf.h"

static const shelf_words MONTH = {"month", "why", "text"};

static screenbook_kept keeping(uint32_t number, uint32_t seen) {
    return (screenbook_kept){.number = number, .seen = seen, .person = SHELF_OWNER, .kind = SCREENBOOK_BLOCK, .doer = SCREENBOOK_BY_HAND,
                             .how = SCREENBOOK_KEPT_TRY};
}

static void t_two_changes_made_from_one_state(ctest_t *test) {
    CHECK(test, shelf_open());
    uint32_t first = shelf_try(SCREENBOOK_BLOCK, "month", "first");
    uint32_t second = shelf_try(SCREENBOOK_BLOCK, "month", "second");
    screenbook_kept event = keeping(second, 0);
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, "month", first));
    CHECK(test, !shelf_kept(&event, &MONTH));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, "month", "first"));
    CHECK_EQ_U64(test, shelf_book()->refused, 1);
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 1);
    event = keeping(second, first);
    CHECK(test, shelf_kept(&event, &MONTH));
}

static void t_what_stands_is_not_kept_again(ctest_t *test) {
    CHECK(test, shelf_open());
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, "month", shelf_try(SCREENBOOK_BLOCK, "month", "first")));
    screenbook_kept event = keeping(1, 1);
    CHECK(test, !shelf_kept(&event, &MONTH));
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 1);
}

static void t_a_number_of_another_document(ctest_t *test) {
    CHECK(test, shelf_open());
    uint32_t bar = shelf_try(SCREENBOOK_BLOCK, "bar", "bar");
    screenbook_kept event = keeping(bar, 0);
    CHECK(test, !shelf_kept(&event, &MONTH));
    event.kind = SCREENBOOK_PAGE;
    CHECK(test, !shelf_kept(&event, &(shelf_words){"bar", "why", "bar"}));
    CHECK_EQ_U64(test, shelf_book()->document_count, 0);
}

static void t_a_number_is_given_once(ctest_t *test) {
    screenbook_tried event = {.number = 5, .person = SHELF_OWNER, .kind = SCREENBOOK_BLOCK, .doer = SCREENBOOK_BY_HAND};
    CHECK(test, shelf_open());
    CHECK(test, shelf_tried(&event, &MONTH));
    CHECK(test, !shelf_tried(&event, &MONTH));
    event.number = 4;
    CHECK(test, !shelf_tried(&event, &MONTH));
    event.number = 6;
    CHECK(test, shelf_tried(&event, &MONTH));
    CHECK_EQ_U64(test, screenbook_next_number(shelf_book()), 7);
}

static void t_only_what_is_there_is_dropped(ctest_t *test) {
    screenbook_dropped event = {.number = 1, .person = SHELF_OWNER, .kind = SCREENBOOK_BLOCK, .doer = SCREENBOOK_BY_HAND,
                                .what = SCREENBOOK_DROPPED_TRY};
    CHECK(test, shelf_open());
    CHECK(test, !shelf_dropped(&event, &(shelf_words){.name = "month"}));
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, "month", "text"), 1);
    CHECK(test, !shelf_dropped(&event, &(shelf_words){.name = "bar"}));
    event.what = SCREENBOOK_DROPPED_STORED;
    CHECK(test, !shelf_dropped(&event, &(shelf_words){.name = "month"}));
    event.what = SCREENBOOK_DROPPED_TRY;
    CHECK(test, shelf_dropped(&event, &(shelf_words){.name = "month"}));
    CHECK(test, !shelf_dropped(&event, &(shelf_words){.name = "month"}));
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 0);
}

static void t_a_kept_one_leaves_only_from_its_place(ctest_t *test) {
    screenbook_dropped event = {.number = 1, .person = SHELF_OWNER, .kind = SCREENBOOK_BLOCK, .doer = SCREENBOOK_BY_HAND,
                                .what = SCREENBOOK_DROPPED_TRY};
    CHECK(test, shelf_open());
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, "month", shelf_try(SCREENBOOK_BLOCK, "month", "one")));
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, "month", shelf_try(SCREENBOOK_BLOCK, "month", "two")));
    CHECK(test, !shelf_dropped(&event, &(shelf_words){.name = "month"}));
    event.what = SCREENBOOK_DROPPED_STORED;
    CHECK(test, !shelf_dropped(&event, &(shelf_words){.name = "month"}));
    event.number = 2;
    CHECK(test, shelf_dropped(&event, &(shelf_words){.name = "month"}));
}

static void t_a_tail_that_does_not_add_up(ctest_t *test) {
    static screenbook_book book;
    static const unsigned char words[] = "monthwhytext";
    screenbook_kept event = keeping(1, 0);
    event.name_bytes = 5;
    event.reason_bytes = 3;
    event.text_bytes = 4;
    CHECK_EQ_U64(test, screenbook_may_keep(&book, &event, (ev_bytes){.bytes = words, .len = 12}), SCREENBOOK_TAKEN);
    CHECK_EQ_U64(test, screenbook_may_keep(&book, &event, (ev_bytes){.bytes = words, .len = 11}), SCREENBOOK_NO_NAME);
    event.text_bytes = 0;
    CHECK_EQ_U64(test, screenbook_may_keep(&book, &event, (ev_bytes){.bytes = words, .len = 8}), SCREENBOOK_NO_TEXT);
    event.name_bytes = 0;
    CHECK_EQ_U64(test, screenbook_may_keep(&book, &event, (ev_bytes){.bytes = words, .len = 3}), SCREENBOOK_NO_NAME);
}

static void t_a_kind_of_a_later_program_is_passed_over(ctest_t *test) {
    enum { LATER = SCREENBOOK_KIND_LAST + 1 };
    screenbook_tried event = {.number = 5, .person = SHELF_OWNER, .kind = LATER, .doer = SCREENBOOK_BY_HAND};
    CHECK(test, shelf_open());
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, "month", "text"), 1);
    CHECK(test, !shelf_tried(&event, &(shelf_words){.name = "month", .reason = "later", .text = "text"}));
    CHECK(test, shelf_shows(LATER, "month", NULL));
    CHECK_EQ_U64(test, shelf_try(SCREENBOOK_BLOCK, "month", "more"), 6);
}

CTEST_SUITE("screenbook_refusal",
            {"two_changes_made_from_one_state", t_two_changes_made_from_one_state},
            {"what_stands_is_not_kept_again", t_what_stands_is_not_kept_again},
            {"a_number_of_another_document", t_a_number_of_another_document},
            {"a_number_is_given_once", t_a_number_is_given_once},
            {"only_what_is_there_is_dropped", t_only_what_is_there_is_dropped},
            {"a_kept_one_leaves_only_from_its_place", t_a_kept_one_leaves_only_from_its_place},
            {"a_tail_that_does_not_add_up", t_a_tail_that_does_not_add_up},
            {"a_kind_of_a_later_program_is_passed_over", t_a_kind_of_a_later_program_is_passed_over})
