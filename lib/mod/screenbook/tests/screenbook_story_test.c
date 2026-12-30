#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/screenbook/tests/screenbook_shelf.h"

static const char NIGHTS[] = "nights";
static const char MONTH[] = "month";

static void t_a_try_changes_nothing_for_others(ctest_t *test) {
    screenbook_found found;
    const screenbook_asker owner = {.person = 99, .owner = true};
    CHECK(test, shelf_open());
    uint32_t number = shelf_try(SCREENBOOK_BLOCK, MONTH, "{\"a\":1}");
    CHECK_EQ_U64(test, number, 1);
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, MONTH, NULL));
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 0);
    CHECK(test, screenbook_a_try(shelf_book(), number, &owner, &found));
    CHECK(test, core_str_eq(found.text, core_str_from_cstr("{\"a\":1}")));
    CHECK(test, core_str_eq(found.name, core_str_from_cstr(MONTH)));
    CHECK(test, !screenbook_a_try(shelf_book(), 2, &owner, &found));
}

static void t_a_try_is_seen_by_its_maker_and_the_owners(ctest_t *test) {
    screenbook_found found;
    const screenbook_asker maker = {.person = SHELF_OWNER};
    const screenbook_asker other = {.person = SHELF_HELPER};
    CHECK(test, shelf_open());
    uint32_t number = shelf_try(SCREENBOOK_BLOCK, MONTH, "text");
    CHECK(test, screenbook_a_try(shelf_book(), number, &maker, &found));
    CHECK(test, !screenbook_a_try(shelf_book(), number, &other, &found));
    CHECK(test, found.version == NULL && found.text.len == 0);
    CHECK(test, !screenbook_a_try(shelf_book(), number, &(screenbook_asker){0}, &found));
}

static void t_kept_stands_and_undo_goes_back_step_by_step(ctest_t *test) {
    const screenbook_name month = {.name = core_str_from_cstr(MONTH), .kind = SCREENBOOK_BLOCK};
    CHECK(test, shelf_open());
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, shelf_try(SCREENBOOK_BLOCK, MONTH, "one")));
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, shelf_try(SCREENBOOK_BLOCK, MONTH, "two")));
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, shelf_try(SCREENBOOK_BLOCK, MONTH, "three")));
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 3);
    CHECK_EQ_U64(test, screenbook_before(shelf_book(), &month), 2);
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, 2));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, MONTH, "two"));
    CHECK_EQ_U64(test, screenbook_before(shelf_book(), &month), 1);
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, 1));
    CHECK_EQ_U64(test, screenbook_before(shelf_book(), &month), 0);
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, 3));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, MONTH, "three"));
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 6);
    CHECK_EQ_U64(test, screenbook_next_number(shelf_book()), 4);
}

static void t_the_history_names_who_and_why(ctest_t *test) {
    const screenbook_name month = {.name = core_str_from_cstr(MONTH), .kind = SCREENBOOK_BLOCK};
    CHECK(test, shelf_open());
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, shelf_try(SCREENBOOK_BLOCK, MONTH, "one")));
    CHECK(test, shelf_take_out(SCREENBOOK_BLOCK, MONTH));
    const screenbook_document *document = screenbook_document_of(shelf_book(), &month);
    CHECK(test, document != NULL);
    if (document == NULL) return;
    CHECK_EQ_U64(test, screenbook_steps_held(document), 2);
    CHECK_EQ_U64(test, document->steps[0].how, SCREENBOOK_TAKEN_OUT);
    CHECK_EQ_U64(test, document->steps[0].before, 1);
    CHECK_EQ_U64(test, document->steps[0].doer, SCREENBOOK_BY_HAND);
    CHECK_EQ_U64(test, document->steps[1].number, 1);
    CHECK_EQ_U64(test, document->steps[1].person, SHELF_OWNER);
    CHECK_EQ_U64(test, document->steps[1].doer, SCREENBOOK_BY_AGENT);
    CHECK_EQ_MEM(test, document->steps[1].reason, document->steps[1].reason_bytes, "it reads better", 15);
    CHECK(test, document->steps[1].when_us > shelf_t0);
}

static void t_out_of_use_the_built_in_stands_and_undo_brings_it_back(ctest_t *test) {
    const screenbook_name month = {.name = core_str_from_cstr(MONTH), .kind = SCREENBOOK_BLOCK};
    core_str_t names[2];
    CHECK(test, shelf_open());
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, shelf_try(SCREENBOOK_BLOCK, MONTH, "one")));
    CHECK_EQ_U64(test, screenbook_names(shelf_book(), SCREENBOOK_BLOCK, names, 2), 1);
    CHECK(test, shelf_take_out(SCREENBOOK_BLOCK, MONTH));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, MONTH, NULL));
    CHECK_EQ_U64(test, screenbook_names(shelf_book(), SCREENBOOK_BLOCK, names, 2), 0);
    CHECK_EQ_U64(test, screenbook_before(shelf_book(), &month), 1);
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, MONTH, 1));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, MONTH, "one"));
    CHECK_EQ_U64(test, screenbook_changes(shelf_book()), 3);
}

static void t_a_block_and_a_page_of_one_name_are_two(ctest_t *test) {
    core_str_t names[4];
    CHECK(test, shelf_open());
    CHECK(test, shelf_keep(SCREENBOOK_BLOCK, NIGHTS, shelf_try(SCREENBOOK_BLOCK, NIGHTS, "block")));
    CHECK(test, shelf_keep(SCREENBOOK_PAGE, NIGHTS, shelf_try(SCREENBOOK_PAGE, NIGHTS, "page")));
    CHECK(test, shelf_shows(SCREENBOOK_BLOCK, NIGHTS, "block"));
    CHECK(test, shelf_shows(SCREENBOOK_PAGE, NIGHTS, "page"));
    CHECK_EQ_U64(test, screenbook_names(shelf_book(), SCREENBOOK_PAGE, names, 4), 1);
    CHECK_EQ_U64(test, screenbook_names(shelf_book(), SCREENBOOK_PAGE, names, 0), 0);
}

static void t_no_book_answers_as_an_empty_one(ctest_t *test) {
    const screenbook_name month = {.name = core_str_from_cstr(MONTH), .kind = SCREENBOOK_BLOCK};
    const screenbook_asker owner = {.person = 1, .owner = true};
    screenbook_found found;
    core_str_t names[1];
    CHECK(test, !screenbook_now(NULL, &month, &found));
    CHECK(test, !screenbook_a_try(NULL, 1, &owner, &found));
    CHECK_EQ_U64(test, screenbook_changes(NULL), 0);
    CHECK_EQ_U64(test, screenbook_names(NULL, SCREENBOOK_BLOCK, names, 1), 0);
}

CTEST_SUITE("screenbook_story",
            {"a_try_changes_nothing_for_others", t_a_try_changes_nothing_for_others},
            {"a_try_is_seen_by_its_maker_and_the_owners", t_a_try_is_seen_by_its_maker_and_the_owners},
            {"kept_stands_and_undo_goes_back_step_by_step", t_kept_stands_and_undo_goes_back_step_by_step},
            {"the_history_names_who_and_why", t_the_history_names_who_and_why},
            {"out_of_use_the_built_in_stands_and_undo_brings_it_back", t_out_of_use_the_built_in_stands_and_undo_brings_it_back},
            {"a_block_and_a_page_of_one_name_are_two", t_a_block_and_a_page_of_one_name_are_two},
            {"no_book_answers_as_an_empty_one", t_no_book_answers_as_an_empty_one})
