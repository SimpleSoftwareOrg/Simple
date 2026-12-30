#include <string.h>

#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

static const char rights_knowhow[] = "{\"name\":\"knowhow\",\"title\":\"Know-how\",\"address\":\"/knowhow\",\"says\":\"How we run the bar and the door\","
                                     "\"need\":[\"owner\"],\"menu\":{\"place\":5,\"icon\":\"help\"},\"blocks\":[{\"block\":\"articles\"}]}";

static bool rights_blocks(void) {
    return page_screens_try_nights("door_sum", "Door sum", "owner") && page_screens_keep(1) &&
           page_screens_try_nights("stock_sum", "Stock sum", "stock 2") && page_screens_keep(2) &&
           page_screens_try_nights("till_sum", "Till sum", "till 1") && page_screens_keep(3);
}

static void t_a_stored_need_closes_a_page_and_its_place_in_the_menu(ctest_t *test) {
    static const page_screens_look_case before[] = {
        {"/nights", "page02", "/knowhow", "There is no such page"}, {"/knowhow", "page02", "Know-how", "There is no such page"}};
    static const page_screens_look_case after[] = {
        {"/nights", "page02", "Earlier nights", "/knowhow"},
        {"/knowhow", "page02", "There is no such page for you.", "article"},
        {"/nights", "page01", "/knowhow", "There is no such page"},
        {"/knowhow", "page01", "Know-how", "There is no such page"},
    };
    CHECK(test, page_screens_start());
    page_screens_all(test, before, sizeof before / sizeof before[0]);
    CHECK_EQ_STR(test, page_screens_try("page", "knowhow", rights_knowhow) ? "tried" : keys_kit_reply, "tried");
    CHECK(test, page_screens_keep(1));
    page_screens_all(test, after, sizeof after / sizeof after[0]);
}

static void t_a_page_with_closed_blocks_is_the_page_without_them(ctest_t *test) {
    static char without[PAGE_KIT_REPLY_BYTES];
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, rights_blocks() ? "kept" : keys_kit_reply, "kept");
    CHECK_EQ_STR(test, page_screens_kept_nights("{\"block\":\"earlier_nights\"}", 4, 0) ? "kept" : keys_kit_reply, "kept");
    CHECK(test, page_screens_shows("/nights", "page02", "Earlier nights"));
    memcpy(without, page_kit_reply, sizeof without);
    CHECK_EQ_STR(test, page_screens_kept_nights("{\"block\":\"door_sum\",\"counts\":true},{\"block\":\"stock_sum\",\"width\":\"half\"},"
                                                "{\"block\":\"till_sum\",\"width\":\"third\"},{\"block\":\"earlier_nights\"}",
                                                5, 4)
                           ? "kept"
                           : keys_kit_reply,
                 "kept");
    CHECK(test, page_screens_shows("/nights", "page02", "Earlier nights"));
    CHECK_EQ_STR(test, page_kit_reply, without);
    CHECK(test, page_screens_shows("/nights", "page01", "Door sum as a list"));
}

static void t_a_kept_page_that_fits_no_more_gives_way_to_the_built_in_one(ctest_t *test) {
    static const page_screens_look_case kept[] = {{"/nights", "page02", "b4__root", "Earlier nights"}};
    static const page_screens_look_case fallen[] = {
        {"/nights", "page02", "Earlier nights", "does not fit this program"},
        {"/nights", "page01", "The stored page \\\"nights\\\" does not fit this program any more.", "b4__root"},
    };
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, page_screens_kept_nights("{\"block\":\"coming\"}", 1, 0) ? "kept" : keys_kit_reply, "kept");
    page_screens_all(test, kept, 1);
    CHECK(test, page_screens_spoil(SCREENBOOK_PAGE, "nights", "need"));
    page_screens_all(test, fallen, sizeof fallen / sizeof fallen[0]);
}

static void t_a_new_block_that_fits_no_more_is_left_out(ctest_t *test) {
    static const page_screens_look_case fallen[] = {
        {"/nights", "page02", "Earlier nights", "Short nights"},
        {"/nights", "page02", "Earlier nights", "short_nights"},
        {"/nights", "page01", "The stored block \\\"short_nights\\\" is not here, or does not fit this program. It is left out.", "Short nights"},
    };
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try_nights("short_nights", "Short nights", "basic") && page_screens_keep(1));
    CHECK(test, page_screens_kept_nights("{\"block\":\"short_nights\"},{\"block\":\"earlier_nights\"}", 2, 0));
    CHECK(test, page_screens_shows("/nights", "page02", "Short nights as a list"));
    CHECK(test, page_screens_spoil(SCREENBOOK_BLOCK, "short_nights", "calendar.upcoming"));
    page_screens_all(test, fallen, sizeof fallen / sizeof fallen[0]);
}

CTEST_SUITE("page_screens_rights",
            {"a_stored_need_closes_a_page_and_its_place_in_the_menu", t_a_stored_need_closes_a_page_and_its_place_in_the_menu},
            {"a_page_with_closed_blocks_is_the_page_without_them", t_a_page_with_closed_blocks_is_the_page_without_them},
            {"a_kept_page_that_fits_no_more_gives_way_to_the_built_in_one", t_a_kept_page_that_fits_no_more_gives_way_to_the_built_in_one},
            {"a_new_block_that_fits_no_more_is_left_out", t_a_new_block_that_fits_no_more_is_left_out}, )
