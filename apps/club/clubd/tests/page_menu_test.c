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

static const char *const MENU_PEOPLE[MENU_TOKENS] = {"page01", "page02", "page04"};
static const char *const MENU_STRANGERS[MENU_TOKENS] = {"page05", "page06"};

static void t_tonight_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/", MENU_PEOPLE), "4972789079f7c6a5 c474e4a24534beb6");
}

static void t_nights_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/nights", MENU_PEOPLE), "ec9aa7ad54446f24 7057fd16d6adb9f1");
}

static void t_a_night_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/night/2027-01-16", MENU_PEOPLE), "6a1e699815cdf238 47a83d034e38a886");
}

static void t_my_shifts_is_as_it_was(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/shifts", MENU_PEOPLE), "b307901ddc9772e6 ab3c9addf4fcd14c");
}

static void t_who_is_not_known_gets_the_same_menu_as_before(ctest_t *test) {
    CHECK_EQ_STR(test, menu_sums("/menu", MENU_STRANGERS), "ae05810b09d9fcdf ae05810b09d9fcdf");
    CHECK(test, page_kit_says("not known here") && !page_kit_says("_page__") && !page_kit_says("My shifts"));
}

static const char *const MENU_SHOWN[] = {"\"children\":[\"_page__0\",\"_page__1\",\"_page__2\",\"_page__3\",\"_page__4\"]",
                                         "\"_go./\"", "\"_go./nights\"", "\"_go./shifts\"", "\"_go./bar\"", "\"_go./knowhow\"",
                                         "\"text\":\"Tonight\"", "\"text\":\"Nights\"", "\"text\":\"My shifts\"", "\"text\":\"Bar\"", "\"text\":\"Know-how\""};

static void menu_check_listed(ctest_t *test, uint32_t width, const char *token) {
    CHECK(test, menu_get("/menu", width, token));
    for (size_t index = 0; index < sizeof MENU_SHOWN / sizeof MENU_SHOWN[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(MENU_SHOWN[index]) ? MENU_SHOWN[index] : "", MENU_SHOWN[index]);
    }
    CHECK(test, !page_kit_says("_page__5") && !page_kit_says("There is nothing") && !page_kit_says("No other pages are set"));
}

static void t_the_menu_lists_the_five_pages_at_every_width(ctest_t *test) {
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    for (uint32_t width = 0; width < MENU_WIDTHS; width++) {
        menu_check_listed(test, width, "page01");
        CHECK(test, page_kit_says("https://www.example.org") && page_kit_says("https://keys.example.org"));
        menu_check_listed(test, width, "page02");
        CHECK(test, page_kit_says("https://www.example.org") && !page_kit_says("https://keys.example.org"));
        menu_check_listed(test, width, "page04");
    }
}

static void t_the_menu_lists_the_pages_when_no_link_is_set(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    menu_check_listed(test, 0, "page02");
    CHECK(test, !page_kit_says("openUrl"));
}

static uint32_t menu_count_in(const char *text, const char *needle) {
    uint32_t found = 0;
    size_t length = strlen(needle);
    for (const char *place = strstr(text, needle); place != NULL; place = strstr(place + length, needle)) found++;
    return found;
}

static void t_nights_groups_by_week_and_cuts_long_name(ctest_t *test) {
    CHECK(test, page_kit_start(MENU_LINKS) && page_kit_club());
    CHECK(test, menu_get("/nights", 0, "page02"));
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"This week\""), 1);
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"Next week\""), 1);
    CHECK_EQ_U64(test, menu_count_in(page_kit_reply, "\"Later\""), 0);
    CHECK(test, page_kit_says("Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6"));
    CHECK(test, !page_kit_says("everybody wh"));
}

CTEST_SUITE("clubd_page_menu", {"tonight_is_as_it_was", t_tonight_is_as_it_was}, {"nights_is_as_it_was", t_nights_is_as_it_was},
            {"nights_groups_by_week_and_cuts_long_name", t_nights_groups_by_week_and_cuts_long_name},
            {"a_night_is_as_it_was", t_a_night_is_as_it_was}, {"my_shifts_is_as_it_was", t_my_shifts_is_as_it_was},
            {"who_is_not_known_gets_the_same_menu_as_before", t_who_is_not_known_gets_the_same_menu_as_before},
            {"the_menu_lists_the_five_pages_at_every_width", t_the_menu_lists_the_five_pages_at_every_width},
            {"the_menu_lists_the_pages_when_no_link_is_set", t_the_menu_lists_the_pages_when_no_link_is_set})
