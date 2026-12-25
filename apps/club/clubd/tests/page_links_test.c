#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { LINKS_SETTING_BYTES = 512, LINKS_LONGEST = 200 };

static const char LINKS_GOOD[] = "https://staff.example.org/door";
static const char LINKS_LEFT_OUT[] = "clubd: PAGE_LINKS: the link site is left out";
static const char LINKS_LABEL_64[] = "https://aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.example/";
static const char LINKS_LABEL_63[] = "https://aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.example/";

static bool links_started(const char *odd) {
    static char setting[LINKS_SETTING_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, setting, sizeof setting)) return false;
    core_buf_put_str(&text, core_str_from_cstr("PAGE_LINKS=site="));
    core_buf_put_str(&text, core_str_from_cstr(odd));
    core_buf_put_str(&text, core_str_from_cstr(";staff="));
    core_buf_put_str(&text, core_str_from_cstr(LINKS_GOOD));
    core_buf_put_str(&text, core_str_from_cstr("\n"));
    return !core_buf_overflow(&text) && page_kit_start(core_buf_cstr(&text)) && page_kit_club();
}

static void links_page_of(ctest_t *test, const char *address, bool shown) {
    CHECK(test, links_started(address));
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page04"), 200);
    CHECK(test, page_kit_says(LINKS_GOOD) && page_kit_says("Staff app") && page_kit_says("Masks and Mirrors"));
    CHECK_EQ_STR(test, page_kit_says(address) == shown ? address : "", address);
    CHECK_EQ_U64(test, page_kit_says("Our website"), shown);
    CHECK_EQ_U64(test, kit_said(LINKS_LEFT_OUT), !shown);
    CHECK_EQ_U64(test, kit_said("is left out"), !shown);
    CHECK_EQ_U64(test, kit_said(address + strlen("https://")), 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_an_odd_link_is_left_out_and_the_page_stays(ctest_t *test) {
    static const char *const odd[] = {"https://site.example.org:99999/", "https://our_site.example.org/", "https://d..example/", "https://name%40d.example/",
                                      "https://[::1]/", "https://?x", LINKS_LABEL_64};
    for (size_t index = 0; index < sizeof odd / sizeof odd[0]; index++) links_page_of(test, odd[index], false);
}

static void t_a_link_with_somebody_before_its_host_is_left_out(ctest_t *test) {
    static const char *const odd[] = {"https://name@d.example/", "https://user:password@d.example/", "https://name%2540d.example/", "HTTPS://d.example/"};
    for (size_t index = 0; index < sizeof odd / sizeof odd[0]; index++) links_page_of(test, odd[index], false);
}

static void t_every_link_the_settings_take_is_on_the_page(ctest_t *test) {
    static const char *const good[] = {"https://d.example", "https://d.example:65535/x", "https://d.example?to=a@b.example", "https://d.example#@name",
                                       "https://d.example/@name", "https://192.0.2.7/", "https://D.Example/%40<x>", LINKS_LABEL_63};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) links_page_of(test, good[index], true);
}

static void t_the_longest_link_of_the_settings_is_on_the_page(ctest_t *test) {
    static char address[LINKS_LONGEST + 2];
    memset(address, 'a', sizeof address - 1u);
    memcpy(address, "https://d.example/", 18);
    address[200] = '\0';
    links_page_of(test, address, true);
    address[200] = 'a';
    address[201] = '\0';
    links_page_of(test, address, false);
}

static void t_a_need_says_who_gets_a_link(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_LINKS=keys:everyone=https://keys.example.org;staff:owner=https://staff.example.org;site=https://www.example.org\n"));
    CHECK(test, page_kit_club());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK(test, page_kit_says("https://keys.example.org") && !page_kit_says("staff.example.org") && page_kit_says("https://www.example.org"));
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page01"), 200);
    CHECK(test, page_kit_says("https://keys.example.org") && page_kit_says("https://staff.example.org") && page_kit_says("https://www.example.org"));
    CHECK(test, clubd_kit_stopped());
}

CTEST_SUITE("clubd_page_links", {"a_need_says_who_gets_a_link", t_a_need_says_who_gets_a_link},
            {"an_odd_link_is_left_out_and_the_page_stays", t_an_odd_link_is_left_out_and_the_page_stays},
            {"a_link_with_somebody_before_its_host_is_left_out", t_a_link_with_somebody_before_its_host_is_left_out},
            {"every_link_the_settings_take_is_on_the_page", t_every_link_the_settings_take_is_on_the_page},
            {"the_longest_link_of_the_settings_is_on_the_page", t_the_longest_link_of_the_settings_is_on_the_page})
