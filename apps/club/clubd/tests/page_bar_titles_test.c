#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "apps/club/face/tests/invented/invented_menu.h"
#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/money/pos/items/items.h"

enum { BAR_TITLES_TARGET_BYTES = 128, BAR_TITLES_ARTICLE_BYTES = 40 };

static const char BAR_TITLES_VIEWED[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n";
static items_menu bar_titles_hostile_menu;

static uint32_t bar_titles_count(const char *needle) {
    uint32_t found = 0;
    size_t length = strlen(needle);
    for (const char *place = strstr(page_kit_reply, needle); place != NULL; place = strstr(place + length, needle)) found++;
    return found;
}

static bool bar_titles_has_raw_control(const char *text) {
    for (const unsigned char *byte = (const unsigned char *)text; *byte != '\0'; byte++) {
        if (*byte < 0x20u && *byte != '\n') return true;
    }
    return false;
}

static bool bar_titles_get(const char *address, const char *token) {
    char target[BAR_TITLES_TARGET_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", address);
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200;
}

static void t_a_group_carries_its_name_as_title_once(ctest_t *test) {
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n"));
    CHECK(test, bar_titles_get("/bar/group/10", "page02"));
    CHECK(test, page_kit_says("\"title\":\"Long drinks\"") && page_kit_says("\"# Long drinks\""));
    CHECK_EQ_U64(test, bar_titles_count("Long drinks"), 2);
    CHECK(test, page_kit_says("\"_back./bar\"") && page_kit_says("\"component\":\"Card\""));
    CHECK(test, !page_kit_says("The menu"));
}

static void t_a_drink_carries_its_name_as_title_once(ctest_t *test) {
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n"));
    CHECK(test, bar_titles_get("/bar/101", "page02"));
    CHECK(test, page_kit_says("\"title\":\"Paper Moon\"") && page_kit_says("\"# Paper Moon\""));
    CHECK_EQ_U64(test, bar_titles_count("Paper Moon"), 2);
    CHECK(test, page_kit_says("\"_back./bar\"") && page_kit_says("\"price_cents\":650"));
    CHECK(test, page_kit_says("\"juiSize\":\"title\"") && page_kit_says("\"### Recipe\""));
    CHECK(test, page_kit_says("\"label\":{\"@call\":\"formatString\""));
}

static void t_an_unknown_thing_keeps_the_plain_title(ctest_t *test) {
    static const char *const missing[] = {"/bar/group/999", "/bar/999", "/bar/group/0", "/bar/0", "/bar/group/new-999", "/bar/new-999"};
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n"));
    for (size_t index = 0; index < sizeof missing / sizeof missing[0]; index++) {
        CHECK(test, bar_titles_get(missing[index], "page02"));
        CHECK_EQ_STR(test, page_kit_says("\"title\":\"Menu and prices\"") ? "" : missing[index], "");
    }
    CHECK(test, bar_titles_get("/bar/group/abc", "page02") && page_kit_says("There is no such page for you."));
}

static bool bar_titles_put_hostile(void) {
    items_menu *live = (items_menu *)(uintptr_t)clubd_page_state(&clubd_kit_sim.memory.pages.ports, "pos.menu", sizeof(items_menu));
    if (live == NULL || !invented_menu_fill(INVENTED_HOSTILE, &bar_titles_hostile_menu)) return false;
    *live = bar_titles_hostile_menu;
    return true;
}

static void bar_titles_check_hostile(ctest_t *test, const char *address) {
    CHECK(test, bar_titles_get(address, "page02"));
    CHECK(test, !bar_titles_has_raw_control(page_kit_reply));
    CHECK(test, !page_kit_says("\"title\":\"Menu and prices\""));
    CHECK(test, page_kit_says("\"title\":\""));
}

static void t_a_hostile_name_stays_words_in_the_title(ctest_t *test) {
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n") && bar_titles_put_hostile());
    bar_titles_check_hostile(test, "/bar/group/10");
    bar_titles_check_hostile(test, "/bar/101");
}

static void bar_titles_check_no_wait(ctest_t *test, const char *token) {
    CHECK_EQ_I64(test, page_kit_get("/look?at=/bar/104&wide=412&line=38", token), 200);
    CHECK(test, !page_kit_says("New price waiting"));
    CHECK(test, !page_kit_says("\"juiTone\":\"warning\""));
    CHECK(test, !page_kit_says("do not have access to the money"));
}

static void t_one_drink_says_nothing_of_a_waiting_price(ctest_t *test) {
    CHECK(test, till_kit_club(BAR_TITLES_VIEWED));
    CHECK(test, keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234"));
    bar_titles_check_no_wait(test, "page01");
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    bar_titles_check_no_wait(test, "service_reader");
    CHECK(test, till_kit_club(BAR_TITLES_VIEWED));
    CHECK(test, keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234"));
    bar_titles_check_no_wait(test, "page02");
}

static void t_the_page_bar_keeps_every_byte(ctest_t *test) {
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n"));
    CHECK(test, bar_titles_get("/bar", "page02"));
    CHECK(test, page_kit_says("\"title\":\"Bar\"") && page_kit_says("Long drinks") && page_kit_says("Beer"));
    CHECK(test, !page_kit_says("Waiting for the till") && page_kit_says("\"/bar/group/10\""));
}

static void bar_titles_check_article(ctest_t *test) {
    char address[BAR_TITLES_ARTICLE_BYTES];
    CHECK(test, keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\""));
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    CHECK(test, book != NULL && book->count == 1);
    (void)snprintf(address, sizeof address, "/knowhow/%u", (unsigned)book->articles[0].article);
    CHECK(test, bar_titles_get(address, "page02") && page_kit_says("\"title\":\"Closing the bar\""));
}

static void t_an_article_and_a_post_keep_their_titles(ctest_t *test) {
    char settings[256];
    int written = snprintf(settings, sizeof settings, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    CHECK(test, written > 0 && (size_t)written < sizeof settings && posts_kit_club(settings));
    bar_titles_check_article(test);
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says("\"title\":\"Quiz night: bring"));
}

static bool bar_titles_list_has(const char *token, const char *words) {
    return bar_titles_get("/bar", token) && page_kit_says(words);
}

static void t_a_group_with_nothing_on_sale_is_for_owners(ctest_t *test) {
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n"));
    CHECK(test, bar_titles_list_has("page01", "Stock: Spirits") && bar_titles_list_has("page01", "\"Beer\""));
    CHECK(test, !bar_titles_list_has("page02", "Stock: Spirits") && bar_titles_list_has("page02", "\"Beer\""));
    CHECK(test, !bar_titles_list_has("page03", "Stock: Spirits"));
}

static bool bar_titles_wide(const char *token) {
    return page_kit_get("/look?at=/bar&wide=1200&line=80", token) == 200 && page_kit_says("\"_b21\"") && page_kit_says("The menu");
}

static void bar_titles_check_columns(ctest_t *test) {
    CHECK(test, page_kit_says("\"_pair__main\",\"component\":\"Column\",\"weight\":2,\"children\":[\"_b24\"]"));
    CHECK(test, page_kit_says("\"_pair__side\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b21\"]"));
}

static void t_the_menu_stands_at_the_right_only_beside_changes(ctest_t *test) {
    CHECK(test, till_kit_club("PAGE_BLOCKS=on\n"));
    CHECK(test, bar_titles_wide("page01") && !page_kit_says("_pair"));
    CHECK(test, keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234"));
    CHECK(test, bar_titles_wide("page01"));
    bar_titles_check_columns(test);
    CHECK(test, bar_titles_wide("page02") && !page_kit_says("_pair") && !page_kit_says("\"_b24\""));
}

CTEST_SUITE("page_bar_titles",
            {"the_menu_stands_at_the_right_only_beside_changes", t_the_menu_stands_at_the_right_only_beside_changes},
            {"a_group_with_nothing_on_sale_is_for_owners", t_a_group_with_nothing_on_sale_is_for_owners},
            {"a_group_carries_its_name_as_title_once", t_a_group_carries_its_name_as_title_once},
            {"a_drink_carries_its_name_as_title_once", t_a_drink_carries_its_name_as_title_once},
            {"an_unknown_thing_keeps_the_plain_title", t_an_unknown_thing_keeps_the_plain_title},
            {"a_hostile_name_stays_words_in_the_title", t_a_hostile_name_stays_words_in_the_title},
            {"one_drink_says_nothing_of_a_waiting_price", t_one_drink_says_nothing_of_a_waiting_price},
            {"the_page_bar_keeps_every_byte", t_the_page_bar_keeps_every_byte},
            {"an_article_and_a_post_keep_their_titles", t_an_article_and_a_post_keep_their_titles})
