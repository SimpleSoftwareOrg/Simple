#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { MENU_SUM_BYTES = 8, MENU_WIDTHS = 2, MENU_TARGET_BYTES = 128, MENU_TOKENS = 3, MENU_PART_BYTES = 32 };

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
    CHECK_EQ_STR(test, menu_sums("/", MENU_STAFF), "f2babd89e37479f5 735420a95cf53a6a");
    CHECK_EQ_STR(test, menu_sums("/nights", MENU_STAFF), "b058254c5257079d 616cda8d542f810d");
    CHECK_EQ_STR(test, menu_sums("/night/2027-01-16", MENU_STAFF), "7e78cf959ce59b09 c5f4212d3a6d295b");
    CHECK_EQ_STR(test, menu_sums("/shifts", MENU_STAFF), "9c7f80113d407a6a 86f6fcc3a714fd92");
    CHECK_EQ_STR(test, menu_sums("/menu", MENU_STAFF), "9eb1ac02f5c32f12 84b80ee4db5600d9");
}

static void t_the_pages_of_an_owner_have_one_more_entry_when_wide(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/", MENU_OWNER), "258d3d829df5afd1 02417886b7a21e53");
    CHECK_EQ_STR(test, menu_sums("/nights", MENU_OWNER), "9d3bfc76a59beb6c cd8e8aa088ef6578");
    CHECK_EQ_STR(test, menu_sums("/night/2027-01-16", MENU_OWNER), "41862dddfb29fc24 063a7346b165f849");
    CHECK_EQ_STR(test, menu_sums("/shifts", MENU_OWNER), "d945c397eff4ba2d a320ffba2f0b4060");
}

static void t_who_is_not_known_gets_the_same_menu_as_before(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/menu", MENU_STRANGERS), "ae05810b09d9fcdf ae05810b09d9fcdf");
    CHECK(test, page_kit_says("not known here") && !page_kit_says("_page__") && !page_kit_says("My shifts"));
}

static const char *const MENU_NARROW[] = {"\"_go./knowhow\"", "\"text\":\"Know-how\""};
static const char MENU_ONE[] = "\"children\":[\"_page__0\"]";
static const char MENU_TWO[] = "\"children\":[\"_page__0\",\"_page__1\"]";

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
    CHECK(test, page_kit_says(MENU_TWO) == (width == 0) && page_kit_says("\"Posts\"") && page_kit_says("\"_go./posts\""));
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

static void t_the_name_of_a_week_is_a_heading_and_no_part_of_a_button(ctest_t *test) {
    static const char *const weeks[] = {"this", "next", "later"};
    static const char *const words[] = {"\"#### This week\"", "\"#### Next week\"", "\"#### Later\""};
    char part[MENU_PART_BYTES];
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    for (uint32_t width = 0; width < MENU_WIDTHS; width++) {
        CHECK(test, menu_get("/nights", width, "page02"));
        CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "__night_line\",\"action\":"), 1);
        CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "__later\",\"coming__night_open\"]"), 1);
        for (uint32_t week = 0; week < sizeof weeks / sizeof weeks[0]; week++) {
            (void)snprintf(part, sizeof part, "__%s_words\"", weeks[week]);
            CHECK_EQ_U64(test, menu_count_in(page_kit_reply, words[week]), 1);
            CHECK_EQ_U64(test, menu_count_in(page_kit_reply, part), 2);
        }
    }
}

static void t_nights_groups_by_week_and_cuts_long_name(ctest_t *test) {
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    CHECK(test, menu_get("/nights", 0, "page02"));
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"This week\""), 1);
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"Next week\""), 1);
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"Later\""), 0);
    CHECK(test, page_kit_says("Slow Music and Long Letters: an evening\xE2\x80\xA6"));
    CHECK(test, !page_kit_says("evening for"));
}

CTEST_SUITE("clubd_page_menu", {"the_pages_of_staff_are_as_they_were", t_the_pages_of_staff_are_as_they_were},
            {"the_pages_of_an_owner_have_one_more_entry_when_wide", t_the_pages_of_an_owner_have_one_more_entry_when_wide},
            {"the_name_of_a_week_is_a_heading_and_no_part_of_a_button", t_the_name_of_a_week_is_a_heading_and_no_part_of_a_button},
            {"nights_groups_by_week_and_cuts_long_name", t_nights_groups_by_week_and_cuts_long_name},
            {"who_is_not_known_gets_the_same_menu_as_before", t_who_is_not_known_gets_the_same_menu_as_before},
            {"the_menu_lists_the_pages_at_every_width", t_the_menu_lists_the_pages_at_every_width},
            {"the_menu_lists_the_pages_when_no_link_is_set", t_the_menu_lists_the_pages_when_no_link_is_set})
