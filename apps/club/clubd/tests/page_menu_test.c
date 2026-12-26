#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { MENU_SUM_BYTES = 8, MENU_WIDTHS = 2, MENU_TARGET_BYTES = 128, MENU_TOKENS = 3 };

static const char MENU_LINKS[] = "PAGE_BLOCKS=on\nPAGE_NOTE=Practice run\nPAGE_LINKS=keys:owner=https://keys.example.org;"
                                 "staff:everyone=https://staff.example.org;shift_sheet=https://sheet.example.org;site=https://www.example.org\n";
static const char *const MENU_ASKED[MENU_WIDTHS] = {"390&line=35", "1280&line=80"};

static bool menu_get(const char *address, uint32_t width, const char *token) {
    static char target[MENU_TARGET_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=%s", address, MENU_ASKED[width]);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200;
}

static bool menu_add(const char *address, uint32_t width, const char *const *tokens, char *into) {
    static char all[MENU_TOKENS * PAGE_KIT_REPLY_BYTES];
    uint8_t sum[SHA256_BYTES];
    size_t used = 0;
    for (uint32_t index = 0; index < MENU_TOKENS && tokens[index] != NULL; index++) {
        size_t length;
        if (!menu_get(address, width, tokens[index])) return false;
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

static void t_the_pages_of_staff_are_as_they_were(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/", MENU_STAFF), "4c46013bd7103510 79e96c6ec95f7070");
    CHECK_EQ_STR(test, menu_sums("/nights", MENU_STAFF), "6f24f274fa0c597d 0a00ed2b05431a7e");
    CHECK_EQ_STR(test, menu_sums("/night/2027-01-16", MENU_STAFF), "644b56d03bb77277 29e7afcb77fc653e");
    CHECK_EQ_STR(test, menu_sums("/shifts", MENU_STAFF), "5afc98b8e5aa724a a51ac618fb906dcd");
    CHECK_EQ_STR(test, menu_sums("/menu", MENU_STAFF), "5dea28ff518bf418 670e8067e5d2ce48");
}

static void t_the_pages_of_an_owner_have_one_more_entry_when_wide(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/", MENU_OWNER), "6ca65c3d21b0e594 8b572a7539744d96");
    CHECK_EQ_STR(test, menu_sums("/nights", MENU_OWNER), "ea09a9c5fd929533 317eaa3785ba0e8e");
    CHECK_EQ_STR(test, menu_sums("/night/2027-01-16", MENU_OWNER), "19e4842407715955 8e5992186c7e8902");
    CHECK_EQ_STR(test, menu_sums("/shifts", MENU_OWNER), "2bc0dc21931c0188 34572e652aff2225");
}

static void t_who_is_not_known_gets_the_same_menu_as_before(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/menu", MENU_STRANGERS), "ae05810b09d9fcdf ae05810b09d9fcdf");
    CHECK(test, page_kit_says("not known here") && !page_kit_says("_page__") && !page_kit_says("My shifts"));
}

static const char *const MENU_SHOWN[] = {"\"_go./\"", "\"_go./nights\"", "\"_go./shifts\"", "\"_go./bar\"", "\"_go./knowhow\"",
                                         "\"text\":\"Tonight\"", "\"text\":\"Nights\"", "\"text\":\"My shifts\"", "\"text\":\"Bar\"", "\"text\":\"Know-how\""};
static const char MENU_FIVE[] = "\"children\":[\"_page__0\",\"_page__1\",\"_page__2\",\"_page__3\",\"_page__4\"]";
static const char MENU_SIX[] = "\"children\":[\"_page__0\",\"_page__1\",\"_page__2\",\"_page__3\",\"_page__4\",\"_page__5\"]";

static void menu_check_listed(ctest_t *test, uint32_t width, const char *token) {
    CHECK(test, menu_get("/menu", width, token));
    for (size_t index = 0; index < sizeof MENU_SHOWN / sizeof MENU_SHOWN[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(MENU_SHOWN[index]) ? MENU_SHOWN[index] : "", MENU_SHOWN[index]);
    }
    CHECK(test, !page_kit_says("There is nothing") && !page_kit_says("No other pages are set"));
}

static void menu_check_staff(ctest_t *test, uint32_t width, const char *token) {
    menu_check_listed(test, width, token);
    CHECK(test, page_kit_says(MENU_FIVE) && !page_kit_says("\"Posts\"") && !page_kit_says("/posts"));
}

static void menu_check_owner(ctest_t *test, uint32_t width) {
    menu_check_listed(test, width, "page01");
    CHECK(test, page_kit_says(MENU_SIX) && page_kit_says("\"text\":\"Posts\"") && page_kit_says("\"_go./posts\""));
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

CTEST_SUITE("clubd_page_menu", {"the_pages_of_staff_are_as_they_were", t_the_pages_of_staff_are_as_they_were},
            {"the_pages_of_an_owner_have_one_more_entry_when_wide", t_the_pages_of_an_owner_have_one_more_entry_when_wide},
            {"who_is_not_known_gets_the_same_menu_as_before", t_who_is_not_known_gets_the_same_menu_as_before},
            {"the_menu_lists_the_pages_at_every_width", t_the_menu_lists_the_pages_at_every_width},
            {"the_menu_lists_the_pages_when_no_link_is_set", t_the_menu_lists_the_pages_when_no_link_is_set})
