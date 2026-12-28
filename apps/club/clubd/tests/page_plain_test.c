#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_reads.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { PLAIN_SUM_BYTES = 8, PLAIN_WIDTHS = 2, PLAIN_TARGET_BYTES = 128, PLAIN_SUMS_BYTES = PLAIN_WIDTHS * (PLAIN_SUM_BYTES * 2 + 1) };

static const char *const PLAIN_ASKED[PLAIN_WIDTHS] = {"412&line=38", "1200&line=80"};
static char plain_sums[PLAIN_SUMS_BYTES];

static bool plain_add(const char *address, uint32_t width, const char *holds) {
    static char target[PLAIN_TARGET_BYTES];
    uint8_t sum[SHA256_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=%s", address, PLAIN_ASKED[width]);
    clubd_kit_sim.client_count = 0;
    if (written <= 0 || (size_t)written >= sizeof target || page_kit_get(target, "page01") != 200) return false;
    if (!page_kit_says(holds) || page_kit_says("There is no such page")) return false;
    if (!sha256_of(page_kit_reply, strlen(page_kit_reply), sum)) return false;
    char *into = plain_sums + width * (PLAIN_SUM_BYTES * 2 + 1);
    for (size_t index = 0; index < PLAIN_SUM_BYTES; index++) (void)snprintf(into + index * 2, 3, "%02x", sum[index]);
    return true;
}

static const char *plain_of(const char *address, const char *holds) {
    for (uint32_t width = 0; width < PLAIN_WIDTHS; width++) {
        if (!plain_add(address, width, holds)) return "not drawn";
    }
    plain_sums[PLAIN_SUM_BYTES * 2] = ' ';
    return plain_sums;
}

static bool plain_bar(void) {
    return till_kit_club("PAGE_BLOCKS=on\n") &&
           keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234");
}

static void t_the_bar_pages(ctest_t *test) {
    CHECK(test, plain_bar());
    CHECK_EQ_STR(test, plain_of("/bar", "Long drinks"), "bc032a9ec02a467e a657ff0c159caa2f");
    CHECK_EQ_STR(test, plain_of("/bar/group/10", "Paper Moon"), "7fdfa0a1538a0a83 e02ad6740dc01efb");
    CHECK_EQ_STR(test, plain_of("/bar/101", "Paper Moon"), "5eeef52afecd02d0 75e1f43e56d0f2a6");
}

static void t_the_other_products(ctest_t *test) {
    CHECK(test, plain_bar());
    CHECK_EQ_STR(test, plain_of("/bar/501", "_b23"), "a9f82f1ba5b1f056 3354afc8ba059d9b");
    CHECK_EQ_STR(test, plain_of("/bar/999", "_b23"), "d52ce41cc3cf0b0c 545851f29b958074");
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
    CHECK_EQ_STR(test, plain_of("/knowhow", "Closing the bar"), "fe505b4800c7c9c8 5b0633113dcb5b18");
    CHECK_EQ_STR(test, plain_of(address, "Wipe the counter."), "946055bd0abd4cf2 67ddb71955d94e6e");
}

static bool plain_posts(void) {
    static char lines[PLAIN_TARGET_BYTES * 8];
    int written = snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    return written > 0 && (size_t)written < sizeof lines && posts_kit_club(lines);
}

static const char *plain_post(posts_kit_which which) {
    static char address[PLAIN_TARGET_BYTES];
    (void)snprintf(address, sizeof address, "/posts/%s", posts_kit_numbers[which]);
    return plain_of(address, posts_kit_texts[which]);
}

static void t_the_list_of_posts(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK_EQ_STR(test, plain_of("/posts", "Quiz night"), "3cb887b68597e1ed 46ef51e841356716");
}

static void t_one_post_that_waits(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK_EQ_STR(test, plain_post(POSTS_KIT_WAITING), "ed668ab1f86813bf 94726bdab82b3065");
}

static void t_one_post_that_is_planned(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK_EQ_STR(test, plain_post(POSTS_KIT_PLANNED), "26c64386a11ddca1 3e14ad12b85f81ce");
}

static void t_one_post_that_was_not_sent(ctest_t *test) {
    CHECK(test, plain_posts());
    CHECK_EQ_STR(test, plain_post(POSTS_KIT_NOT_SENT), "e5263bcdfa5aab76 5df555ac2419ab84");
}

CTEST_SUITE("clubd_page_plain", {"the_bar_pages", t_the_bar_pages}, {"the_other_products", t_the_other_products},
            {"the_know_how_pages", t_the_know_how_pages}, {"the_list_of_posts", t_the_list_of_posts},
            {"one_post_that_waits", t_one_post_that_waits}, {"one_post_that_is_planned", t_one_post_that_is_planned},
            {"one_post_that_was_not_sent", t_one_post_that_was_not_sent})
