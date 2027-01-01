#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { MENU_SUM_BYTES = 8, MENU_WIDTHS = 2, MENU_TARGET_BYTES = 128, MENU_TOKENS = 3, MENU_CELL_BYTES = 96 };

static const char MENU_LINKS[] = "PAGE_BLOCKS=on\nPAGE_NOTE=Practice run\nPAGE_LINKS=keys:owner=https://keys.example.org;"
                                 "staff:everyone=https://staff.example.org;shift_sheet=https://sheet.example.org;site=https://www.example.org\n";
static const char *const MENU_ASKED[MENU_WIDTHS] = {"390&line=35", "1280&line=80"};

static bool menu_get(const char *address, uint32_t width, const char *token) {
    static char target[MENU_TARGET_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=%s", address, MENU_ASKED[width]);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200;
}

static void menu_without_next(void) {
    char *from = strstr(page_kit_reply, ",\"next\":[");
    char *end = from == NULL ? NULL : strchr(from, ']');
    if (end != NULL) memmove(from, end + 1, strlen(end));
}

static bool menu_add(const char *address, uint32_t width, const char *const *tokens, char *into) {
    static char all[MENU_TOKENS * PAGE_KIT_REPLY_BYTES];
    uint8_t sum[SHA256_BYTES];
    size_t used = 0;
    for (uint32_t index = 0; index < MENU_TOKENS && tokens[index] != NULL; index++) {
        size_t length;
        if (!menu_get(address, width, tokens[index])) return false;
        menu_without_next();
        length = strlen(page_kit_reply) + 1u;
        memcpy(all + used, page_kit_reply, length);
        used += length;
    }
    if (!sha256_of(all, used, sum)) return false;
    for (size_t index = 0; index < MENU_SUM_BYTES; index++) (void)snprintf(into + index * 2, 3, "%02x", sum[index]);
    return true;
}

static const char *menu_sums(const char *address, const char *const *tokens) {
    static char words[MENU_WIDTHS * (MENU_SUM_BYTES * 2 + 1)];
    if (!page_kit_start(MENU_LINKS) || !page_kit_club()) return "no club";
    for (uint32_t width = 0; width < MENU_WIDTHS; width++) {
        if (!menu_add(address, width, tokens, words + width * (MENU_SUM_BYTES * 2 + 1))) return "no answer";
    }
    words[MENU_SUM_BYTES * 2] = ' ';
    return words;
}

static const char *const MENU_OWNER[MENU_TOKENS] = {"page01"};
static const char *const MENU_STAFF[MENU_TOKENS] = {"page02", "page04"};
static const char *const MENU_STRANGERS[MENU_TOKENS] = {"page05", "page06"};

static void t_tonight_of_staff_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/", MENU_STAFF), "7d2273dcff7289fb 0517179f4b5afa4e");
}

static void t_nights_of_staff_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/nights", MENU_STAFF), "dc4fd7f83e36c4f9 ddd3b23b3835c141");
}

static void t_a_night_of_staff_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/night/2027-01-16", MENU_STAFF), "d52249849ada034e bd3f6e4c6db5f239");
}

static void t_shifts_of_staff_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/shifts", MENU_STAFF), "a305b3fbff1ae1ac 9a475454c827c4c4");
}

static void t_more_of_staff_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/menu", MENU_STAFF), "1a2f4e386316689f 11eb5dc256755658");
}

static void t_tonight_of_an_owner_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/", MENU_OWNER), "37fb6eb7e146a67d 53040fdfcecbfa4f");
}

static void t_nights_of_an_owner_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/nights", MENU_OWNER), "206b6dc573f2b1a7 4c3313d80177dcaa");
}

static void t_a_night_of_an_owner_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/night/2027-01-16", MENU_OWNER), "d7da6f6584a90b34 fb889e422d4c5c9b");
}

static void t_shifts_of_an_owner_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/shifts", MENU_OWNER), "7cbb21ade1416ad7 0a711777e26983ce");
}

static void t_who_is_not_known_gets_the_same_menu_as_before(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/menu", MENU_STRANGERS), "b478fa38981464fc b478fa38981464fc");
    CHECK(test, page_kit_says("not known here") && !page_kit_says("_page__") && !page_kit_says("My shifts"));
}

static const char *const MENU_NARROW[] = {"\"_go./knowhow\"", "\"text\":\"Know-how\""};
static const char MENU_ONE[] = "\"children\":[\"_page__0\"]";
static const char MENU_THREE[] = "\"children\":[\"_page__0\",\"_page__1\",\"_page__2\"]";

static void menu_check_listed(ctest_t *test, uint32_t width, const char *token) {
    CHECK(test, menu_get("/menu", width, token));
    if (width == 0) {
        for (size_t index = 0; index < sizeof MENU_NARROW / sizeof MENU_NARROW[0]; index++) {
            CHECK_EQ_STR(test, page_kit_says(MENU_NARROW[index]) ? MENU_NARROW[index] : "", MENU_NARROW[index]);
        }
    } else {
        CHECK(test, !page_kit_says("_page__0"));
    }
    CHECK(test, !page_kit_says("There is nothing") && !page_kit_says("No other pages are set"));
}

static void menu_check_staff(ctest_t *test, uint32_t width, const char *token) {
    menu_check_listed(test, width, token);
    CHECK(test, page_kit_says(MENU_ONE) == (width == 0) && !page_kit_says("\"Posts\"") && !page_kit_says("/posts"));
}

static void menu_check_owner(ctest_t *test, uint32_t width) {
    menu_check_listed(test, width, "page01");
    CHECK(test, page_kit_says(MENU_THREE) == (width == 0) && page_kit_says("\"Posts\"") && page_kit_says("\"_go./posts\""));
}

static void t_the_menu_lists_the_pages_at_every_width(ctest_t *test) {
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    for (uint32_t width = 0; width < MENU_WIDTHS; width++) {
        menu_check_owner(test, width);
        CHECK(test, page_kit_says("https://www.example.org") && page_kit_says("https://keys.example.org"));
        menu_check_staff(test, width, "page02");
        CHECK(test, page_kit_says("https://www.example.org") && !page_kit_says("https://keys.example.org"));
        menu_check_staff(test, width, "page04");
    }
}

static void t_the_menu_lists_the_pages_when_no_link_is_set(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    menu_check_staff(test, 0, "page02");
    CHECK(test, !page_kit_says("openUrl"));
}

static uint32_t menu_count_in(const char *text, const char *needle) {
    uint32_t found = 0;
    size_t length = strlen(needle);
    for (const char *place = strstr(text, needle); place != NULL; place = strstr(place + length, needle)) found++;
    return found;
}

static void t_nights_names_every_coming_night_once(ctest_t *test) {
    static const char *const names[] = {"Masks and Mirrors", "Velvet Saturday", "Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6",
                                        "Paper Lanterns", "The Quiet Room", "Winter Garden", "Red Thread"};
    char cell[MENU_CELL_BYTES];
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    for (uint32_t width = 0; width < MENU_WIDTHS; width++) {
        CHECK(test, menu_get("/nights", width, "page02"));
        CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"coming\":7,"), 1);
        for (uint32_t night = 0; night < sizeof names / sizeof names[0]; night++) {
            (void)snprintf(cell, sizeof cell, "\"title\":\"%s\"", names[night]);
            CHECK_EQ_U64(test, menu_count_in(page_kit_reply, cell), 1);
        }
    }
}

static void t_nights_opens_the_month_at_the_first_coming_night(ctest_t *test) {
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    CHECK(test, menu_get("/nights", 0, "page02"));
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"component\":\"Calendar\""), 1);
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"today_day\":\"2027-01-15\",\"chosen_day\":\"2027-01-15\""), 1);
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"to\":\"/night/2027-01-21\""), 1);
    CHECK(test, !page_kit_says("\"This week\""));
}

static const char *menu_says_of(const char *name) {
    const pageaddress_row *row = clubd_plan_row(name);
    return row == NULL ? "missing" : row->says;
}

static void menu_check_says(ctest_t *test, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, page_kit_says(words[index]));
}

static void t_every_page_of_the_list_says_what_is_there(ctest_t *test) {
    static const char *const phone[] = {
        "\"title\":\"More\"", "\"### More\"", "\"label\":\"More\"",
        "How we run the bar and the door", "What waits, what goes out, what did not",
        "Know-how, How we run the bar and the door", "Posts, What waits, what goes out, what did not"};
    static const char *const desk[] = {"\"title\":\"All pages\"", "\"### All pages\"", "\"label\":\"All pages\""};
    CHECK_EQ_STR(test, menu_says_of("nights"), "The month and every night");
    CHECK_EQ_STR(test, menu_says_of("shifts"), "Your coming nights and times");
    CHECK_EQ_STR(test, menu_says_of("bar"), "The menu and its prices");
    CHECK_EQ_STR(test, menu_says_of("knowhow"), "How we run the bar and the door");
    CHECK_EQ_STR(test, menu_says_of("posts"), "What waits, what goes out, what did not");
    CHECK_EQ_STR(test, menu_says_of("tonight"), NULL);
    CHECK_EQ_STR(test, menu_says_of("menu"), NULL);
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    CHECK(test, menu_get("/menu", 0, "page01"));
    menu_check_says(test, phone, sizeof phone / sizeof phone[0]);
    CHECK(test, menu_get("/menu", 1, "page01"));
    menu_check_says(test, desk, sizeof desk / sizeof desk[0]);
}

static void menu_check_absent(ctest_t *test, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, !page_kit_says(words[index]));
}

static void t_staff_and_owner_see_the_entries_they_saw(ctest_t *test) {
    static const char *const staff_yes[] = {"\"_page__0\"", "\"_go./knowhow\""};
    static const char *const staff_no[] = {"\"_page__1\"", "\"_go./posts\"", "\"_go./money\""};
    static const char *const owner_yes[] = {"\"_page__0\"", "\"_page__1\"", "\"_page__2\"", "\"_go./shifts\"", "\"_go./knowhow\"", "\"_go./posts\""};
    static const char *const owner_no[] = {"\"_page__3\""};
    static const char *const small_yes[] = {"The menu and its prices", "How we run the bar and the door"};
    static const char *const small_no[] = {"What waits, what goes out, what did not"};
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    CHECK(test, menu_get("/menu", 0, "page02"));
    menu_check_says(test, staff_yes, sizeof staff_yes / sizeof staff_yes[0]);
    menu_check_absent(test, staff_no, sizeof staff_no / sizeof staff_no[0]);
    CHECK(test, menu_get("/menu", 0, "page01"));
    menu_check_says(test, owner_yes, sizeof owner_yes / sizeof owner_yes[0]);
    menu_check_absent(test, owner_no, sizeof owner_no / sizeof owner_no[0]);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/menu&wide=320&line=30", "page02"), 200);
    menu_check_says(test, small_yes, sizeof small_yes / sizeof small_yes[0]);
    menu_check_absent(test, small_no, sizeof small_no / sizeof small_no[0]);
}

CTEST_SUITE("clubd_page_menu", {"tonight_of_staff_is_as_it_was", t_tonight_of_staff_is_as_it_was},
            {"nights_of_staff_is_as_it_was", t_nights_of_staff_is_as_it_was},
            {"a_night_of_staff_is_as_it_was", t_a_night_of_staff_is_as_it_was},
            {"shifts_of_staff_is_as_it_was", t_shifts_of_staff_is_as_it_was},
            {"more_of_staff_is_as_it_was", t_more_of_staff_is_as_it_was},
            {"tonight_of_an_owner_is_as_it_was", t_tonight_of_an_owner_is_as_it_was},
            {"nights_of_an_owner_is_as_it_was", t_nights_of_an_owner_is_as_it_was},
            {"a_night_of_an_owner_is_as_it_was", t_a_night_of_an_owner_is_as_it_was},
            {"shifts_of_an_owner_is_as_it_was", t_shifts_of_an_owner_is_as_it_was},
            {"nights_names_every_coming_night_once", t_nights_names_every_coming_night_once},
            {"nights_opens_the_month_at_the_first_coming_night", t_nights_opens_the_month_at_the_first_coming_night},
            {"who_is_not_known_gets_the_same_menu_as_before", t_who_is_not_known_gets_the_same_menu_as_before},
            {"the_menu_lists_the_pages_at_every_width", t_the_menu_lists_the_pages_at_every_width},
            {"the_menu_lists_the_pages_when_no_link_is_set", t_the_menu_lists_the_pages_when_no_link_is_set},
            {"every_page_of_the_list_says_what_is_there", t_every_page_of_the_list_says_what_is_there},
            {"staff_and_owner_see_the_entries_they_saw", t_staff_and_owner_see_the_entries_they_saw})
