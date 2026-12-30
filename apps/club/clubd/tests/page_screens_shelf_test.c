#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_screens_kit.h"

enum { SHELF_ARGUMENT_BYTES = 256, SHELF_TWICE = 2 };

static const char shelf_undo[] = "\"action\":\"undo\",\"kind\":\"block\",\"name\":\"earlier_nights\"";
static const char shelf_document[] =
    "{\"name\":\"earlier_nights\",\"title\":\"Fifth nights\",\"says\":\"Nights to come\",\"need\":[\"basic\"],"
    "\"sources\":[{\"name\":\"nights\",\"read\":\"calendar.upcoming\",\"arguments\":{\"limit\":3}}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"head\",\"list\"]},"
    "{\"id\":\"head\",\"component\":\"Text\",\"text\":\"Fifth nights as a list\"},"
    "{\"id\":\"list\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title_short\"}}]}";

static const page_screens_look_case shelf_built_in[] = {{"/nights", "page02", "Earlier nights", "nights as a list"},
                                                        {"/nights", "page01", "Earlier nights", "nights as a list"}};
static const page_screens_look_case shelf_first[] = {{"/nights", "page02", "Three nights as a list", "Fifth nights"},
                                                     {"/nights", "page01", "Three nights as a list", "Fifth nights"}};
static const page_screens_look_case shelf_second[] = {{"/nights", "page02", "Fifth nights as a list", "Three nights"},
                                                      {"/nights", "page01", "Fifth nights as a list", "Three nights"}};

static void shelf_shows(ctest_t *test, const page_screens_look_case looks[SHELF_TWICE]) {
    page_screens_all(test, looks, SHELF_TWICE);
    page_screens_all(test, looks, SHELF_TWICE);
}

static bool shelf_keep_over(uint32_t number, uint32_t stands) {
    static char arguments[SHELF_ARGUMENT_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"keep\",\"number\":%u,\"confirm\":true,\"seen\":%u", (unsigned)number, (unsigned)stands);
    return written > 0 && (size_t)written < sizeof arguments && page_screens_call(arguments);
}

static bool shelf_first_kept(void) {
    return page_screens_start() && page_screens_try_nights("earlier_nights", "Three nights", "basic") && page_screens_keep(1);
}

static bool shelf_second_tried(void) {
    return page_screens_change("block", "earlier_nights", shelf_document, 1);
}

static void t_after_each_keep_and_undo_the_new_words_stand(ctest_t *test) {
    CHECK(test, page_screens_start());
    shelf_shows(test, shelf_built_in);
    CHECK(test, page_screens_try_nights("earlier_nights", "Three nights", "basic"));
    shelf_shows(test, shelf_built_in);
    CHECK(test, page_screens_keep(1));
    shelf_shows(test, shelf_first);
    CHECK(test, shelf_second_tried() && shelf_keep_over(2, 1));
    shelf_shows(test, shelf_second);
    CHECK(test, page_screens_call(shelf_undo));
    shelf_shows(test, shelf_first);
    CHECK(test, page_screens_call(shelf_undo));
    shelf_shows(test, shelf_built_in);
}

static void t_a_try_and_what_stands_keep_their_own_words(ctest_t *test) {
    static const page_screens_look_case tries[] = {{"/nights?try=2", "page01", "Fifth nights as a list", "\"text\":\"Three nights as a list\""},
                                                   {"/nights?try=1", "page01", "Three nights as a list", "Fifth nights"},
                                                   {"/nights?try=2", "page02", "Three nights as a list", "Fifth nights"},
                                                   {"/nights?try=2", "page01", "Fifth nights as a list", "\"text\":\"Three nights as a list\""}};
    CHECK(test, shelf_first_kept() && shelf_second_tried());
    page_screens_all(test, tries, sizeof tries / sizeof tries[0]);
    shelf_shows(test, shelf_first);
}

static void t_after_a_new_start_the_kept_words_stand(ctest_t *test) {
    CHECK(test, shelf_first_kept());
    shelf_shows(test, shelf_first);
    CHECK(test, shelf_second_tried() && shelf_keep_over(2, 1));
    CHECK(test, keys_kit_restart());
    shelf_shows(test, shelf_second);
    CHECK(test, page_screens_call(shelf_undo) && keys_kit_restart());
    shelf_shows(test, shelf_first);
}

CTEST_SUITE("page_screens_shelf", {"after_each_keep_and_undo_the_new_words_stand", t_after_each_keep_and_undo_the_new_words_stand},
            {"a_try_and_what_stands_keep_their_own_words", t_a_try_and_what_stands_keep_their_own_words},
            {"after_a_new_start_the_kept_words_stand", t_after_a_new_start_the_kept_words_stand})
