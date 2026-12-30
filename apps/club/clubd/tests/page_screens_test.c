#include <string.h>

#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

static const char screens_page[] = "{\"name\":\"overview\",\"title\":\"Overview\",\"address\":\"/own/overview\",\"says\":\"What comes\","
                                   "\"need\":[\"basic\"],\"menu\":{\"place\":3,\"icon\":\"calendarToday\"},"
                                   "\"blocks\":[{\"block\":\"short_nights\"},{\"block\":\"coming\"}]}";

static void t_a_kept_block_takes_the_place_of_the_built_in_one(ctest_t *test) {
    static const page_screens_look_case built_in[] = {{"/nights", "page02", "Earlier nights", "Three nights"}};
    static const page_screens_look_case kept[] = {{"/nights", "page02", "Three nights as a list", "Earlier nights"},
                                             {"/nights", "page01", "Three nights as a list", "not kept"}};
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, page_screens_try_nights("earlier_nights", "Three nights", "basic") ? "tried" : keys_kit_reply, "tried");
    page_screens_all(test, built_in, 1);
    CHECK(test, page_screens_keep(1));
    page_screens_all(test, kept, sizeof kept / sizeof kept[0]);
    CHECK(test, page_screens_call("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"earlier_nights\""));
    page_screens_all(test, built_in, 1);
}

static void t_a_try_is_shown_to_owners_with_a_line_and_to_nobody_else(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/nights?try=1", "page01", "Three nights as a list", "This try is not here"},
        {"/nights?try=1", "page01", "\"text\":\"Trying: you see the new version\"", "\"ended\""},
        {"/nights?try=1", "page01", "\"name\":\"screens.keep\",\"context\":{\"number\":\"1\"}", "This try is not here"},
        {"/nights?try=1", "page02", "\"ended\":\"This try is not here any more, or it is not yours. You see what everybody has now.\"", "Three nights"},
        {"/nights?try=1", "page02", "Earlier nights", "screens.keep"},
        {"/nights?try=1", "page02", "Earlier nights", "_try"},
        {"/nights?try=1.before", "page02", "\"ended\"", "_try"},
        {"/nights", "page01", "Earlier nights", "Three nights"},
        {"/nights", "page01", "Earlier nights", "_try"},
    };
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, page_screens_try_nights("earlier_nights", "Three nights", "basic") ? "tried" : keys_kit_reply, "tried");
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_new_page_with_a_new_block_opens_at_its_address(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/own/overview?try=2", "page01", "Short nights as a list", "There is no such page"},
        {"/own/overview?try=2", "page01", "A new page, \\\"Overview\\\", at /own/overview", "There is no such page"},
        {"/own/overview?try=2", "page01", "\"name\":\"screens.keep\",\"context\":{\"number\":\"2\"}", "There is no such page"},
        {"/own/overview?try=2", "page01", "Overview", "There is no such page"},
        {"/own/overview?try=2", "page02", "There is no such page for you.", "Short nights"},
        {"/own/overview", "page01", "There is no such page for you.", "Short nights"},
    };
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try_nights("short_nights", "Short nights", "basic"));
    CHECK(test, page_screens_keep(1));
    CHECK_EQ_STR(test, page_screens_try("page", "overview", screens_page) ? "tried" : keys_kit_reply, "tried");
    CHECK(test, !page_screens_keep(2));
    CHECK(test, strstr(keys_kit_reply, "needs an owner's own yes") != NULL);
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_block_of_owners_never_reaches_a_colleague(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/nights", "page01", "Door sum as a list", "There is no such page"},
        {"/nights", "page02", "Earlier nights", "Door sum as a list"},
        {"/nights", "page02", "Earlier nights", "Door sum"},
        {"/nights", "page02", "Earlier nights", "door_sum"},
    };
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, page_screens_try_nights("door_sum", "Door sum", "owner") ? "tried" : keys_kit_reply, "tried");
    CHECK(test, page_screens_keep(1));
    CHECK(test, page_screens_kept_nights("{\"block\":\"earlier_nights\"},{\"block\":\"door_sum\"}", 2, 0));
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_block_that_is_gone_leaves_the_page_standing(ctest_t *test) {
    static const page_screens_look_case kept[] = {{"/nights", "page02", "Short nights as a list", "There is no such page"}};
    static const page_screens_look_case gone[] = {{"/nights", "page02", "Earlier nights", "Short nights as a list"}};
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try_nights("short_nights", "Short nights", "basic"));
    CHECK(test, page_screens_keep(1));
    CHECK(test, page_screens_kept_nights("{\"block\":\"short_nights\"},{\"block\":\"earlier_nights\"}", 2, 0));
    page_screens_all(test, kept, 1);
    CHECK(test, page_screens_call("\"action\":\"undo\",\"kind\":\"block\",\"name\":\"short_nights\""));
    page_screens_all(test, gone, 1);
}

static void t_a_kept_text_that_fits_no_more_falls_back(ctest_t *test) {
    static const page_screens_look_case kept[] = {{"/nights", "page02", "Three nights as a list", "Earlier nights"}};
    static const page_screens_look_case fallen[] = {
        {"/nights", "page02", "Earlier nights", "Three nights"},
        {"/nights", "page02", "Earlier nights", "does not fit this program"},
        {"/nights", "page01", "Earlier nights", "Three nights"},
        {"/nights", "page01", "does not fit this program any more", "Three nights"},
    };
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try_nights("earlier_nights", "Three nights", "basic"));
    CHECK(test, page_screens_keep(1));
    page_screens_all(test, kept, 1);
    CHECK(test, page_screens_spoil(SCREENBOOK_BLOCK, "earlier_nights", "calendar.upcoming"));
    page_screens_all(test, fallen, sizeof fallen / sizeof fallen[0]);
}

CTEST_SUITE("page_screens",
            {"a_kept_block_takes_the_place_of_the_built_in_one", t_a_kept_block_takes_the_place_of_the_built_in_one},
            {"a_try_is_shown_to_owners_with_a_line_and_to_nobody_else", t_a_try_is_shown_to_owners_with_a_line_and_to_nobody_else},
            {"a_new_page_with_a_new_block_opens_at_its_address", t_a_new_page_with_a_new_block_opens_at_its_address},
            {"a_block_of_owners_never_reaches_a_colleague", t_a_block_of_owners_never_reaches_a_colleague},
            {"a_kept_text_that_fits_no_more_falls_back", t_a_kept_text_that_fits_no_more_falls_back},
            {"a_block_that_is_gone_leaves_the_page_standing", t_a_block_that_is_gone_leaves_the_page_standing}, )
