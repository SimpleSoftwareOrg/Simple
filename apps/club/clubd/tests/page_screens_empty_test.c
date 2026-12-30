#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

static const char empty_first[] = "{\"name\":\"tonight\",\"title\":\"Tonight\",\"address\":\"/\",\"need\":[\"basic\"],"
                                  "\"menu\":{\"place\":1,\"icon\":\"home\"},"
                                  "\"blocks\":[]}";
static const char empty_owners[] = "{\"name\":\"tonight\",\"title\":\"Tonight\",\"address\":\"/\",\"need\":[\"owner\"],"
                                   "\"menu\":{\"place\":1,\"icon\":\"home\"},"
                                   "\"blocks\":[{\"block\":\"tonight\"}]}";
static const char empty_strangers[] = "{\"name\":\"nights\",\"title\":\"Nights\",\"address\":\"/nights\",\"need\":[\"basic\"],"
                                      "\"blocks\":[{\"block\":\"nobody\"},{\"block\":\"short_nights\"}]}";
static const char empty_first_kept[] = "{\"name\":\"tonight\",\"title\":\"This night\",\"address\":\"/\",\"need\":[\"basic\"],"
                                       "\"menu\":{\"place\":1,\"icon\":\"home\"},\"blocks\":[{\"block\":\"short_nights\"}]}";
static const char empty_own[] = "{\"name\":\"own_page\",\"title\":\"Own page\",\"address\":\"/own/page\",\"need\":[\"basic\"],"
                                "\"menu\":{\"place\":7,\"icon\":\"home\"},\"blocks\":[{\"block\":\"short_nights\"}]}";
static const char empty_second[] = "{\"name\":\"second_page\",\"title\":\"Second page\",\"address\":\"/own/page\",\"need\":[\"basic\"],"
                                   "\"blocks\":[{\"block\":\"coming\"}]}";
static const char empty_lines[] = "PAGE_BLOCKS=on\nPAGE_PRESS=screens\n";
static const char empty_undo[] = "\"action\":\"undo\",\"kind\":\"block\",\"name\":\"short_nights\"";

static bool empty_says(const char *words) {
    return strstr(keys_kit_reply, words) != NULL;
}

static bool empty_block(void) {
    return page_screens_try_nights("short_nights", "Short nights", "basic") && page_screens_keep(1);
}

static bool empty_press_keep(const char *number) {
    static char body[PAGE_ASK_BODY_MAX];
    int written = snprintf(body, sizeof body,
                           "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"%s\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}", number);
    if (written <= 0 || (size_t)written >= sizeof body || page_ask_send(body, "page01") != 200 || !page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    return page_ask_yes(page_ask_number, "page01") == 200;
}

static void t_a_page_without_blocks_is_not_taken(ctest_t *test) {
    static const page_screens_look_case still[] = {{"/", "page02", "Masks and Mirrors", "There is nothing here"},
                                                   {"/nights", "page02", "Earlier nights", "There is nothing here"}};
    CHECK(test, page_screens_start());
    CHECK(test, !page_screens_try("page", "tonight", empty_first) && empty_says("blocks: names no block, so the page would be empty."));
    CHECK(test, !page_screens_kept_nights("", 1, 0) && empty_says("blocks: names no block"));
    CHECK(test, page_screens_try_nights("short_nights", "Short nights", "basic"));
    CHECK(test, !page_screens_try("page", "nights", empty_strangers));
    CHECK(test, empty_says("blocks: nobody is not there. A page names blocks of the program or kept ones."));
    CHECK(test, empty_says("blocks: short_nights is only a try. Keep it first: number 1."));
    page_screens_all(test, still, sizeof still / sizeof still[0]);
}

static void t_the_first_page_stays_open_to_everybody(ctest_t *test) {
    CHECK(test, page_screens_start());
    CHECK(test, !page_screens_try("page", "tonight", empty_owners) && empty_says("need: the first page stays open to everybody"));
    CHECK(test, page_screens_shows("/", "page02", "Masks and Mirrors"));
}

static void t_a_block_that_stands_alone_is_not_taken_away(ctest_t *test) {
    static const page_screens_look_case still[] = {{"/nights", "page02", "Short nights as a list", "There is nothing here"}};
    CHECK(test, page_screens_start() && empty_block());
    CHECK(test, page_screens_kept_nights("{\"block\":\"short_nights\"}", 2, 0));
    CHECK(test, !page_screens_call(empty_undo));
    CHECK(test, empty_says("These pages need it: nights. They would be empty without it. Change them first."));
    page_screens_all(test, still, 1);
}

static void t_a_page_does_not_go_back_to_an_empty_one(ctest_t *test) {
    CHECK(test, page_screens_start() && empty_block());
    CHECK(test, page_screens_kept_nights("{\"block\":\"short_nights\"}", 2, 0));
    CHECK(test, page_screens_kept_nights("{\"block\":\"short_nights\"},{\"block\":\"coming\"}", 3, 2));
    CHECK(test, page_screens_call(empty_undo) && empty_says("It is gone from these pages: nights."));
    CHECK(test, !page_screens_call("\"action\":\"undo\",\"kind\":\"page\",\"name\":\"nights\""));
    CHECK(test, empty_says("blocks: none of its blocks is there now: short_nights."));
    CHECK(test, page_screens_call("\"action\":\"undo\",\"kind\":\"page\",\"name\":\"nights\",\"number\":0"));
}

static void t_a_try_whose_block_went_away_is_not_kept(ctest_t *test) {
    CHECK(test, page_screens_start() && empty_block());
    CHECK(test, page_screens_try("page", "tonight", empty_first_kept));
    CHECK(test, page_screens_call(empty_undo));
    CHECK(test, !page_screens_keep(2) && empty_says("blocks: short_nights is not there."));
}

static void t_a_kept_page_without_a_block_to_show_gives_way(ctest_t *test) {
    static const page_screens_look_case kept[] = {{"/", "page02", "Short nights as a list", "There is nothing here"}};
    static const page_screens_look_case fallen[] = {
        {"/", "page02", "Masks and Mirrors", "The stored"},
        {"/", "page02", "Masks and Mirrors", "Short nights"},
        {"/", "page01", "The stored page \\\"tonight\\\" has no block now that can be shown. The one that comes with it stands here.", "nothing here"},
    };
    CHECK(test, page_screens_start() && empty_block());
    CHECK(test, page_screens_try("page", "tonight", empty_first_kept) && page_screens_keep(2));
    page_screens_all(test, kept, 1);
    CHECK(test, page_screens_spoil(SCREENBOOK_BLOCK, "short_nights", "calendar.upcoming"));
    page_screens_all(test, fallen, sizeof fallen / sizeof fallen[0]);
}

static void t_a_page_that_is_only_kept_says_one_sentence(ctest_t *test) {
    static const page_screens_look_case kept[] = {{"/own/page", "page02", "Short nights as a list", "There is nothing here"}};
    static const page_screens_look_case fallen[] = {
        {"/own/page", "page02", "There is nothing here to show you now.", "The stored"},
        {"/own/page", "page01", "The stored block \\\"short_nights\\\" is not here, or does not fit this program. It is left out.", "No other pages"},
    };
    CHECK(test, page_ask_start(empty_lines) && empty_block());
    CHECK(test, page_screens_try("page", "own_page", empty_own) && empty_press_keep("2"));
    page_screens_all(test, kept, 1);
    CHECK(test, !page_screens_try("page", "second_page", empty_second) && empty_says("address: another page already answers at it."));
    CHECK(test, page_screens_spoil(SCREENBOOK_BLOCK, "short_nights", "calendar.upcoming"));
    page_screens_all(test, fallen, sizeof fallen / sizeof fallen[0]);
}

CTEST_SUITE("page_screens_empty", {"a_page_without_blocks_is_not_taken", t_a_page_without_blocks_is_not_taken},
            {"the_first_page_stays_open_to_everybody", t_the_first_page_stays_open_to_everybody},
            {"a_block_that_stands_alone_is_not_taken_away", t_a_block_that_stands_alone_is_not_taken_away},
            {"a_page_does_not_go_back_to_an_empty_one", t_a_page_does_not_go_back_to_an_empty_one},
            {"a_try_whose_block_went_away_is_not_kept", t_a_try_whose_block_went_away_is_not_kept},
            {"a_kept_page_without_a_block_to_show_gives_way", t_a_kept_page_without_a_block_to_show_gives_way},
            {"a_page_that_is_only_kept_says_one_sentence", t_a_page_that_is_only_kept_says_one_sentence})
