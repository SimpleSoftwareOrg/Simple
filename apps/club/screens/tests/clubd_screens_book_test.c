#include <stdio.h>
#include <string.h>

#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"

enum { BOOK_TEXT = 2048, BOOK_WHY = 4096, BOOK_ADDRESS = 128 };

static screenbook_book book;
static char book_words[BOOK_WHY + 1];
static char book_text[BOOK_TEXT];
static const char book_note[] =
    "{\"name\":\"%s\",\"title\":\"A note\",\"need\":[\"basic\"],\"sources\":[{\"name\":\"nights\",\"read\":\"calendar.upcoming\",\"arguments\":{\"limit\":3}}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"A note\"}]}";

static void book_put(uint8_t kind, const char *name, const char *text, bool keep) {
    static unsigned char tail[BOOK_TEXT * 2];
    const ev_head head = {.seq = 1, .time_us = 1798500000000000};
    const screenbook_tried tried = {.number = screenbook_next_number(&book), .person = 1, .kind = kind, .doer = SCREENBOOK_BY_AGENT,
                                    .name_bytes = strlen(name) & UINT16_MAX, .text_bytes = strlen(text) & UINT16_MAX};
    screenbook_found stands;
    const screenbook_name asked = {.kind = kind, .name = core_str_from_cstr(name)};
    const uint32_t seen = screenbook_now(&book, &asked, &stands) ? stands.number : 0;
    const screenbook_kept kept = {.number = tried.number, .seen = seen, .person = 1, .kind = kind, .doer = SCREENBOOK_BY_HAND, .how = SCREENBOOK_KEPT_TRY,
                                  .name_bytes = tried.name_bytes, .text_bytes = tried.text_bytes};
    memcpy(tail, name, tried.name_bytes);
    memcpy(tail + tried.name_bytes, text, tried.text_bytes);
    const ev_bytes bytes = {.bytes = tail, .len = (uint32_t)tried.name_bytes + tried.text_bytes};
    screenbook_book_on_tried(&book, &head, &tried, bytes);
    if (keep) screenbook_book_on_kept(&book, &head, &kept, bytes);
}

static void book_leave(const char *name) {
    const ev_head head = {.seq = 1, .time_us = 1798500000000000};
    screenbook_found found;
    const screenbook_name asked = {.kind = SCREENBOOK_BLOCK, .name = core_str_from_cstr(name)};
    if (!screenbook_now(&book, &asked, &found)) return;
    const screenbook_dropped dropped = {.number = found.number, .person = 1, .kind = SCREENBOOK_BLOCK, .doer = SCREENBOOK_BY_HAND,
                                        .what = SCREENBOOK_DROPPED_STORED, .name_bytes = strlen(name) & UINT16_MAX};
    screenbook_book_on_dropped(&book, &head, &dropped, (ev_bytes){.bytes = (const unsigned char *)name, .len = dropped.name_bytes});
}

static const char *book_block(const char *name) {
    int written = snprintf(book_text, sizeof book_text, book_note, name);
    return written > 0 && (size_t)written < sizeof book_text ? book_text : "";
}

static const char *book_page(const char *name, const char *address, const char *blocks) {
    int written = snprintf(book_text, sizeof book_text, "{\"name\":\"%s\",\"title\":\"A page\",\"address\":\"%s\",\"need\":[\"basic\"],\"blocks\":[%s]}", name,
                           address, blocks);
    return written > 0 && (size_t)written < sizeof book_text ? book_text : "";
}

static const char *book_said(const clubd_screens_change *change, bool *good) {
    core_buf_t why;
    memset(book_words, 0, sizeof book_words);
    *good = core_buf_init(&why, book_words, sizeof book_words - 1) && clubd_screens_check(change, &why);
    return book_words;
}

static const char *book_check(uint8_t kind, const char *name, const char *text) {
    const clubd_screens_change change = {.book = &book, .name = core_str_from_cstr(name), .text = core_str_from_cstr(text), .kind = kind};
    bool good = false;
    const char *said = book_said(&change, &good);
    return good == (said[0] == '\0') ? said : "words and answer do not agree";
}

static bool book_back(uint8_t kind, const char *name, const char *text, const char *words) {
    const clubd_screens_change change = {.book = &book, .name = core_str_from_cstr(name), .text = core_str_from_cstr(text), .kind = kind, .back = true};
    bool good = false;
    const char *said = book_said(&change, &good);
    return strcmp(said, words) == 0 && good;
}

static bool book_stays(uint8_t kind, const char *name, const char *text, const char *words) {
    return !book_back(kind, name, text, words) && strcmp(book_words, words) == 0;
}

static void t_a_page_names_only_blocks_that_are_there(ctest_t *test) {
    memset(&book, 0, sizeof book);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "")), "blocks: names no block, so the page would be empty.");
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"aa\"},{\"block\":\"month\"},{\"block\":\"bb\"}")),
                 "blocks: aa is not there. A page names blocks of the program or kept ones.\n"
                 "blocks: bb is not there. A page names blocks of the program or kept ones.");
    book_put(SCREENBOOK_BLOCK, "aa", book_block("aa"), false);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"aa\"}")),
                 "blocks: aa is only a try. Keep it first: number 1.");
    book_put(SCREENBOOK_BLOCK, "aa", book_block("aa"), true);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"aa\"}")), "");
}

static void t_a_block_a_page_needs_stays(ctest_t *test) {
    memset(&book, 0, sizeof book);
    book_put(SCREENBOOK_BLOCK, "aa", book_block("aa"), true);
    book_put(SCREENBOOK_BLOCK, "bb", book_block("bb"), true);
    CHECK(test, book_back(SCREENBOOK_BLOCK, "aa", "", ""));
    book_put(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"aa\"}"), true);
    book_put(SCREENBOOK_PAGE, "two", book_page("two", "/own/two", "{\"block\":\"aa\"},{\"block\":\"bb\"}"), true);
    book_put(SCREENBOOK_PAGE, "three", book_page("three", "/own/three", "{\"block\":\"aa\"},{\"block\":\"aa\"}"), true);
    CHECK(test, book_stays(SCREENBOOK_BLOCK, "aa", "", "These pages need it: one, three. They would be empty without it. Change them first."));
    CHECK(test, book_back(SCREENBOOK_BLOCK, "bb", "", "It is gone from these pages: two."));
    book_leave("bb");
    CHECK(test, book_stays(SCREENBOOK_BLOCK, "aa", "", "These pages need it: one, two, three. They would be empty without it. Change them first."));
    CHECK(test, book_back(SCREENBOOK_BLOCK, "month", "", ""));
}

static void t_a_page_goes_back_without_what_is_gone(ctest_t *test) {
    memset(&book, 0, sizeof book);
    book_put(SCREENBOOK_BLOCK, "aa", book_block("aa"), true);
    CHECK(test, book_back(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"aa\"}"), ""));
    CHECK(test, book_back(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"aa\"},{\"block\":\"bb\"},{\"block\":\"cc\"}"),
                          "It stands without blocks that are not there now: bb, cc."));
    CHECK(test, book_stays(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"bb\"},{\"block\":\"cc\"}"),
                           "blocks: none of its blocks is there now: bb, cc."));
}

static void t_an_address_of_a_kept_page_is_taken(ctest_t *test) {
    memset(&book, 0, sizeof book);
    book_put(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"month\"}"), true);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "two", book_page("two", "/own/one", "{\"block\":\"month\"}")),
                 "address: another page already answers at it.");
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"earlier_nights\"}")), "");
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "one", book_page("one", "/own/other", "{\"block\":\"month\"}")), "");
}

static void t_a_page_under_a_kept_page_holds_it(ctest_t *test) {
    static const char child[] = "{\"name\":\"two\",\"title\":\"Two\",\"address\":\"/own/two\",\"parent\":\"one\",\"need\":[\"basic\"],"
                                "\"blocks\":[{\"block\":\"month\"}]}";
    memset(&book, 0, sizeof book);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "two", child), "parent: is no page.");
    book_put(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"month\"}"), true);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "two", child), "");
    CHECK(test, book_back(SCREENBOOK_PAGE, "one", "", ""));
    book_put(SCREENBOOK_PAGE, "two", child, true);
    CHECK(test, book_stays(SCREENBOOK_PAGE, "one", "", "These pages need it: two. Their way back leads to it. Change them first."));
    CHECK(test, book_back(SCREENBOOK_PAGE, "two", "", ""));
}

static const char *book_in_menu(uint32_t number, uint32_t place) {
    int written = snprintf(book_text, sizeof book_text,
                           "{\"name\":\"own%u\",\"title\":\"Own %u\",\"address\":\"/own/own%u\",\"need\":[\"basic\"],"
                           "\"menu\":{\"place\":%u,\"icon\":\"event\"},\"blocks\":[{\"block\":\"month\"}]}",
                           (unsigned)number, (unsigned)number, (unsigned)number, (unsigned)place);
    return written > 0 && (size_t)written < sizeof book_text ? book_text : "";
}

static const char book_full[] = "menu: all 15 places are taken, so take another page out of the menu first or leave 'menu' out.";
static const char book_bar[] = "{\"name\":\"bar\",\"title\":\"Bar\",\"address\":\"/bar\",\"need\":[\"basic\"],\"blocks\":[{\"block\":\"categories\"}]}";
static const char *const book_own[] = {"own1", "own2", "own3", "own4", "own5", "own6", "own7", "own8", "own9"};

static void book_fill_menu(ctest_t *test, uint32_t count) {
    memset(&book, 0, sizeof book);
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, book_own[index], book_in_menu(index + 1, index + 10)), "");
        book_put(SCREENBOOK_PAGE, book_own[index], book_in_menu(index + 1, index + 10), true);
    }
}

static void t_a_full_menu_takes_no_other_page(ctest_t *test) {
    book_fill_menu(test, 7);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "own9", book_in_menu(9, 1)), book_full);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "own7", book_in_menu(7, 1)), "");
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "own9", book_page("own9", "/own/own9", "{\"block\":\"month\"}")), "");
    book_put(SCREENBOOK_PAGE, "own7", book_page("own7", "/own/own7", "{\"block\":\"month\"}"), true);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "own9", book_in_menu(9, 1)), "");
}

static void t_a_page_goes_back_only_into_a_menu_with_room(ctest_t *test) {
    book_fill_menu(test, 6);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "bar", book_bar), "");
    book_put(SCREENBOOK_PAGE, "bar", book_bar, true);
    CHECK(test, book_back(SCREENBOOK_PAGE, "bar", "", ""));
    CHECK(test, book_back(SCREENBOOK_PAGE, "own8", book_in_menu(8, 17), ""));
    book_put(SCREENBOOK_PAGE, "own8", book_in_menu(8, 17), true);
    CHECK(test, book_back(SCREENBOOK_PAGE, "bar", "", ""));
    book_put(SCREENBOOK_PAGE, "own9", book_in_menu(9, 18), true);
    CHECK(test, book_stays(SCREENBOOK_PAGE, "bar", "", book_full));
    CHECK(test, book_stays(SCREENBOOK_PAGE, "own10", book_in_menu(10, 19), book_full));
}

static const char *book_address(const char *block) {
    static char address[BOOK_ADDRESS + 1];
    core_buf_t out;
    memset(address, 0, sizeof address);
    const clubd_screens_try tried = {.book = &book, .today = core_str_from_cstr("2027-01-15"), .name = core_str_from_cstr(block), .number = 9,
                                     .kind = SCREENBOOK_BLOCK};
    return core_buf_init(&out, address, BOOK_ADDRESS) && clubd_screens_try_address(&tried, &out) ? address : "none";
}

static void t_a_try_is_seen_where_the_kept_pages_show_the_block(ctest_t *test) {
    memset(&book, 0, sizeof book);
    CHECK_EQ_STR(test, book_address("product"), "/bar/{till}?try=9 (open one of these pages and put ?try=9 behind its address)");
    book_put(SCREENBOOK_PAGE, "drinks", book_page("drinks", "/drinks", "{\"block\":\"product\"}"), false);
    CHECK_EQ_STR(test, book_address("product"), "/bar/{till}?try=9 (open one of these pages and put ?try=9 behind its address)");
    book_put(SCREENBOOK_PAGE, "drinks", book_page("drinks", "/drinks", "{\"block\":\"product\"}"), true);
    CHECK_EQ_STR(test, book_address("product"), "/drinks?try=9");
    CHECK_EQ_STR(test, book_address("month"), "/nights?try=9");
    book_put(SCREENBOOK_PAGE, "nights", book_page("nights", "/nights", "{\"block\":\"earlier_nights\"}"), true);
    CHECK_EQ_STR(test, book_address("month"), "/menu?try=9");
}

static void t_a_form_with_a_page_value_needs_its_address_value(ctest_t *test) {
    core_str_t income = {0};
    memset(&book, 0, sizeof book);
    CHECK(test, clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("night_set_income"), &income));
    CHECK(test, strstr(book_check(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"night_set_income\"}")),
                       pageblocks_form_place_why) != NULL);
    CHECK(test, strstr(book_check(SCREENBOOK_PAGE, "own_month", book_page("own_month", "/own/{month}", "{\"block\":\"night_set_income\"}")),
                       pageblocks_form_place_why) != NULL);
    CHECK(test, strstr(book_check(SCREENBOOK_PAGE, "own_till", book_page("own_till", "/own/{till}", "{\"block\":\"night_set_income\"}")),
                       pageblocks_form_place_why) != NULL);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "own_night", book_page("own_night", "/own/{night}", "{\"block\":\"night_set_income\"}")), "");
    book_put(SCREENBOOK_PAGE, "one", book_page("one", "/own/one", "{\"block\":\"night_set_income\"}"), true);
    book_put(SCREENBOOK_BLOCK, "unread", "{}", true);
    CHECK_EQ_STR(test, book_check(SCREENBOOK_PAGE, "two", book_page("two", "/own/two", "{\"block\":\"unread\"}")), "");
    bool good = false;
    const clubd_screens_change change = {.book = &book, .name = core_str_from_cstr("night_set_income"), .text = income, .kind = SCREENBOOK_BLOCK};
    CHECK(test, strstr(book_said(&change, &good), pageblocks_form_place_why) != NULL && !good);
}

CTEST_SUITE("clubd_screens_book", {"a_try_is_seen_where_the_kept_pages_show_the_block", t_a_try_is_seen_where_the_kept_pages_show_the_block},
            {"a_page_names_only_blocks_that_are_there", t_a_page_names_only_blocks_that_are_there},
            {"a_block_a_page_needs_stays", t_a_block_a_page_needs_stays},
            {"a_page_goes_back_without_what_is_gone", t_a_page_goes_back_without_what_is_gone},
            {"an_address_of_a_kept_page_is_taken", t_an_address_of_a_kept_page_is_taken},
            {"a_page_under_a_kept_page_holds_it", t_a_page_under_a_kept_page_holds_it},
            {"a_full_menu_takes_no_other_page", t_a_full_menu_takes_no_other_page},
            {"a_page_goes_back_only_into_a_menu_with_room", t_a_page_goes_back_only_into_a_menu_with_room},
            {"a_form_with_a_page_value_needs_its_address_value", t_a_form_with_a_page_value_needs_its_address_value})
