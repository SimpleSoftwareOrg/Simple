#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { PLAIN_WIDTHS = 2, PLAIN_TARGET_BYTES = 128 };

static const char *const PLAIN_ASKED[PLAIN_WIDTHS] = {"412&line=38", "1200&line=80"};
static const char PLAIN_CARD[] = "\"component\":\"Card\",\"child\":\"_b";
static const char PLAIN_PAIR[] = "\"_pair\"";

static bool plain_look(const char *address, uint32_t width, const char *holds) {
    static char target[PLAIN_TARGET_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=%s", address, PLAIN_ASKED[width]);
    clubd_kit_sim.client_count = 0;
    if (written <= 0 || (size_t)written >= sizeof target || page_kit_get(target, "page01") != 200) return false;
    return page_kit_says(holds) && !page_kit_says("There is no such page");
}

static bool plain_of(const char *address, const char *holds) {
    for (uint32_t width = 0; width < PLAIN_WIDTHS; width++) {
        if (!plain_look(address, width, holds) || page_kit_says(PLAIN_CARD) || page_kit_says(PLAIN_PAIR)) return false;
    }
    return true;
}

static bool plain_cards_of(const char *address, const char *holds) {
    for (uint32_t width = 0; width < PLAIN_WIDTHS; width++) {
        if (!plain_look(address, width, holds) || !page_kit_says(PLAIN_CARD) || page_kit_says(PLAIN_PAIR)) return false;
    }
    return true;
}

static bool plain_bar(void) {
    return till_kit_club("PAGE_BLOCKS=on\n") &&
           keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234");
}

static void t_tonight_has_cards_and_two_columns_when_wide(ctest_t *test) {
    CHECK(test, plain_bar());
    CHECK(test, plain_look("/", 0, "Coming nights") && page_kit_says(PLAIN_CARD) && !page_kit_says(PLAIN_PAIR));
    CHECK(test, plain_look("/", 1, "Coming nights") && page_kit_says(PLAIN_CARD) && page_kit_says(PLAIN_PAIR));
}

static bool plain_cards_of(const char *address, const char *holds) {
    for (uint32_t width = 0; width < PLAIN_WIDTHS; width++) {
        if (!plain_look(address, width, holds) || !page_kit_says(PLAIN_CARD) || page_kit_says(PLAIN_PAIR)) return false;
    }
    return true;
}

static void t_the_bar_pages(ctest_t *test) {
    CHECK(test, plain_bar());
    CHECK(test, plain_cards_of("/bar", "Long drinks"));
    CHECK(test, plain_cards_of("/bar/group/10", "Paper Moon"));
    CHECK(test, plain_of("/bar/101", "Paper Moon"));
}

static void t_the_other_products(ctest_t *test) {
    CHECK(test, plain_bar());
    CHECK(test, plain_of("/bar/501", "_b23"));
    CHECK(test, plain_of("/bar/999", "_b23"));
}

static bool plain_article(char address[PLAIN_TARGET_BYTES]) {
    if (!plain_bar() || !keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\"")) {
        return false;
    }
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    (void)snprintf(address, PLAIN_TARGET_BYTES, "/knowhow/%u", (unsigned)book->articles[0].article);
    return true;
}

static void t_the_know_how_pages(ctest_t *test) {
    static char address[PLAIN_TARGET_BYTES];
    CHECK(test, plain_article(address));
    CHECK(test, plain_cards_of("/knowhow", "Closing the bar"));
    CHECK(test, plain_of(address, "Wipe the counter."));
}

static bool plain_posts(void) {
    static char lines[PLAIN_TARGET_BYTES * 8];
    int written = snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    return written > 0 && (size_t)written < sizeof lines && posts_kit_club(lines);
}

static bool plain_post(posts_kit_which which) {
    static char address[PLAIN_TARGET_BYTES];
    (void)snprintf(address, sizeof address, "/posts/%s", posts_kit_numbers[which]);
    return plain_of(address, posts_kit_texts[which]);
}

static void t_the_list_of_posts(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK(test, plain_cards_of("/posts", "Quiz night"));
}

static void t_one_post_that_waits(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK(test, plain_post(POSTS_KIT_WAITING));
}

static void t_one_post_that_is_planned(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK(test, plain_post(POSTS_KIT_PLANNED));
}

static void t_one_post_that_was_not_sent(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK(test, plain_post(POSTS_KIT_NOT_SENT));
}

CTEST_SUITE("clubd_page_plain", {"tonight_has_cards_and_two_columns_when_wide", t_tonight_has_cards_and_two_columns_when_wide},
            {"the_bar_pages", t_the_bar_pages}, {"the_other_products", t_the_other_products},
            {"the_know_how_pages", t_the_know_how_pages}, {"the_list_of_posts", t_the_list_of_posts},
            {"one_post_that_waits", t_one_post_that_waits}, {"one_post_that_is_planned", t_one_post_that_is_planned},
            {"one_post_that_was_not_sent", t_one_post_that_was_not_sent})
