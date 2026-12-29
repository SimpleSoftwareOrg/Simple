#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "apps/club/face/pages.h"
#include "ctest/ctest.h"

enum { BLOCKS_TEXTS = 8, BLOCKS_PAGE_BYTES = 32500, BLOCKS_FACTS_BYTES = 2048 };

typedef struct blocks_case {
    const char *target;
    const char *token;
    const char *shows[BLOCKS_TEXTS];
    const char *hides[BLOCKS_TEXTS];
} blocks_case;

static const char BLOCKS_ON[] = "PAGE_BLOCKS=on\n";
static const char BLOCKS_AT_BAR[] = "\"position_name\":\"Bar\"";
static const char BLOCKS_AT_DOOR[] = "\"position_name\":\"Door\"";
static const char BLOCKS_LINKS[] = "PAGE_BLOCKS=on\nPAGE_NOTE=Practice run\nPAGE_LINKS=keys:owner=https://keys.example.org;"
                                   "staff:everyone=https://staff.example.org;shift_sheet=https://sheet.example.org;site=https://www.example.org\n";
static const char *const BLOCKS_CLUB[] = {"Masks and Mirrors", "Velvet Saturday", "Paper Lanterns", "Red Thread", "Owner Example", "Bar Example",
                                          "Door Example", "zz-note-of-bar", "www.example.org", "Practice run", "My shifts"};

static void blocks_check(ctest_t *test, const blocks_case *one) {
    CHECK_EQ_U64(test, page_kit_get(one->target, one->token), 200);
    for (size_t index = 0; index < BLOCKS_TEXTS && one->shows[index] != NULL; index++) {
        CHECK_EQ_STR(test, page_kit_says(one->shows[index]) ? one->shows[index] : one->target, one->shows[index]);
    }
    for (size_t index = 0; index < BLOCKS_TEXTS && one->hides[index] != NULL; index++) {
        CHECK_EQ_STR(test, page_kit_says(one->hides[index]) ? one->hides[index] : "", "");
    }
}

static const blocks_case BLOCKS_CASES[] = {
    {"/look?at=/&wide=412&line=38", "page02",
     {"\"title\":\"Tonight\"", "\"title\":\"Masks and Mirrors\"", "Slow Music and Long Letters", BLOCKS_AT_BAR, "Practice run"},
     {"www.example.org", BLOCKS_AT_DOOR, "zz-note-of-bar", "Velvet Saturday"}},
    {"/look?at=/nights&wide=412&line=38", "page02", {"Velvet Saturday", "Red Thread", "Tonight"}, {"keys.example.org", BLOCKS_AT_DOOR}},
    {"/look?at=/night/2027-01-16&wide=412&line=38", "page02", {"\"night_day\":\"2027-01-16\"", "Velvet Saturday"},
     {"Paper Lanterns", BLOCKS_AT_DOOR, "Door Example"}},
    {"/look?at=/shifts&wide=412&line=38", "page02", {"My shifts", BLOCKS_AT_BAR, "https://sheet.example.org"}, {BLOCKS_AT_DOOR, "keys.example.org"}},
    {"/look?at=/menu&wide=412&line=38", "page02", {"https://staff.example.org", "https://www.example.org"}, {"keys.example.org", "Masks and Mirrors"}},
    {"/look?at=/&wide=412&line=38", "page03", {"Masks and Mirrors", BLOCKS_AT_DOOR}, {BLOCKS_AT_BAR, "Bar Example", "keys.example.org"}},
    {"/look?at=/shifts&wide=412&line=38", "page03", {BLOCKS_AT_DOOR}, {BLOCKS_AT_BAR, "Bar Example"}},
    {"/look?at=/shifts&wide=412&line=38", "page04", {"My shifts"}, {BLOCKS_AT_BAR, BLOCKS_AT_DOOR, "Bar Example", "Door Example"}},
    {"/look?at=/menu&wide=412&line=38", "page01", {"https://keys.example.org", "https://staff.example.org", "https://www.example.org"}, {NULL}},
    {"/look?at=/&wide=412&line=38", "page01", {"Masks and Mirrors"}, {BLOCKS_AT_BAR, BLOCKS_AT_DOOR, "zz-note-of-bar", "www.example.org"}},
};

static void t_each_person_sees_what_is_open_to_them(ctest_t *test) {
    CHECK(test, page_kit_start(BLOCKS_LINKS) && page_kit_club());
    for (size_t index = 0; index < sizeof BLOCKS_CASES / sizeof BLOCKS_CASES[0]; index++) blocks_check(test, &BLOCKS_CASES[index]);
}

static const char *const BLOCKS_PAGES[] = {"/look?at=/&wide=412&line=38", "/look?at=/nights&wide=412&line=38", "/look?at=/night/2027-01-16&wide=412&line=38",
                                           "/look?at=/shifts&wide=412&line=38", "/look?at=/menu&wide=412&line=38"};
enum { BLOCKS_PAGE_COUNT = sizeof BLOCKS_PAGES / sizeof BLOCKS_PAGES[0], BLOCKS_NIGHT = 2 };

static void blocks_check_nothing(ctest_t *test) {
    for (size_t index = 0; index < sizeof BLOCKS_CLUB / sizeof BLOCKS_CLUB[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(BLOCKS_CLUB[index]) ? BLOCKS_CLUB[index] : "", "");
    }
}

static void t_an_unknown_and_a_former_person_see_one_sentence(ctest_t *test) {
    static const char *const tokens[] = {"page06", "page05"};
    CHECK(test, page_kit_start(BLOCKS_LINKS) && page_kit_club());
    for (size_t index = 0; index < BLOCKS_PAGE_COUNT * 2; index++) {
        CHECK_EQ_U64(test, page_kit_get(BLOCKS_PAGES[index / 2], tokens[index % 2]), 200);
        CHECK(test, page_kit_says("This sign-in is not known here. Ask an owner of the club."));
        blocks_check_nothing(test);
    }
    CHECK_EQ_U64(test, page_kit_get(BLOCKS_PAGES[1], "caller02"), 401);
    CHECK_EQ_STR(test, page_kit_reply, "{}");
}

static void t_without_an_address_there_is_no_block_of_links(ctest_t *test) {
    CHECK(test, page_kit_start(BLOCKS_ON) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get(BLOCKS_PAGES[0], "page01"), 200);
    CHECK(test, page_kit_says("Masks and Mirrors") && !page_kit_says("openUrl") && !page_kit_says("Other pages"));
    CHECK_EQ_U64(test, page_kit_get(BLOCKS_PAGES[4], "page01"), 200);
    CHECK(test, page_kit_says("\"_page__2\"") && !page_kit_says("\"_page__3\"") && !page_kit_says("No other pages are set") && !page_kit_says("openUrl"));
}

static bool blocks_menu_ends_with(const char *last, const char *next) {
    return page_kit_says(last) && !page_kit_says(next) && !page_kit_says("No other pages are set");
}

static void t_links_that_are_closed_leave_no_block(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\nPAGE_LINKS=keys=https://keys.example.org\n") && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get(BLOCKS_PAGES[4], "page02"), 200);
    CHECK(test, blocks_menu_ends_with("\"_page__0\"", "\"_page__1\"") && !page_kit_says("keys.example.org"));
    CHECK_EQ_U64(test, page_kit_get(BLOCKS_PAGES[4], "page01"), 200);
    CHECK(test, page_kit_says("https://keys.example.org") && blocks_menu_ends_with("\"_page__2\"", "\"_page__3\""));
}

static void t_the_viewer_sees_open_columns_and_prices_only(ctest_t *test) {
    CHECK_EQ_U64(test, clubd_plan_rules.viewer_classes, 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_MONEY);
    CHECK(test, clubd_plan_rules.classes == club_class_needs);
}

static void t_an_unknown_need_opens_no_page(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\nPAGE_LINKS=keys:boss=https://keys.example.org\n"));
    CHECK_EQ_U64(test, kit_said("no page server: PAGE_LINKS asks for a need that is not known"), 1);
    CHECK_EQ_U64(test, kit_said("serving pages"), 0);
    CHECK_EQ_U64(test, kit_said("keys.example.org"), 0);
    CHECK_EQ_U64(test, page_kit_get(BLOCKS_PAGES[0], "page01"), 0);
}

static void t_an_address_without_a_page_says_so(ctest_t *test) {
    static const char *const targets[] = {"/look?at=/cases/12&wide=412&line=38", "/look?at=/night/2027-02-30&wide=412&line=38",
                                          "/look?at=/night/1969-01-01&wide=412&line=38", "/look?at=/night/1970-01-01&wide=412&line=38",
                                          "/look?at=/night&wide=412&line=38",
                                          "/look?at=/nights/2027-01&wide=412&line=38"};
    CHECK(test, page_kit_start(BLOCKS_ON) && page_kit_club());
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        CHECK_EQ_U64(test, page_kit_get(targets[index], "page02"), 200);
        CHECK_EQ_STR(test, page_kit_says("There is no such page for you.") ? "" : targets[index], "");
        CHECK(test, !page_kit_says("Masks and Mirrors") && !page_kit_says("Velvet Saturday"));
    }
}

static void t_a_list_goes_on_behind_its_last_row(ctest_t *test) {
    static const int64_t four_nights_later = 1800334800;
    CHECK(test, page_kit_start(BLOCKS_ON) && page_kit_club());
    hostsim_wall_set(&clubd_kit_sim, four_nights_later);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights?after=b7.e1000000-0000-0000-0000-000000000003&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("\"title_short\":\"Velvet Saturday\"") && page_kit_says("\"title_short\":\"Masks and Mirrors\""));
    CHECK(test, !page_kit_says("\"title_short\":\"Paper Lanterns\""));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights?after=b7.e1000000-0000-0000-0000-000000000099&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("\"title_short\":\"Velvet Saturday\"") && page_kit_says("\"title_short\":\"Paper Lanterns\""));
}

static void t_the_nights_that_are_over_can_be_reached(ctest_t *test) {
    static const int64_t four_nights_later = 1800334800;
    CHECK(test, page_kit_start(BLOCKS_ON) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Earlier nights") && page_kit_says("No night is over yet.") && !page_kit_says("Show earlier nights"));
    hostsim_wall_set(&clubd_kit_sim, four_nights_later);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Show earlier nights") && page_kit_says("Velvet Saturday") && page_kit_says("\"night_day\":\"2027-01-16\""));
    CHECK(test, !page_kit_says("No night is over yet."));
}

static void t_a_night_of_another_year_has_its_year_in_the_title(ctest_t *test) {
    static const int64_t second_of_january = 1798891200;
    CHECK(test, page_kit_start(BLOCKS_ON) && page_kit_club());
    hostsim_wall_set(&clubd_kit_sim, second_of_january);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/night/2026-12-31&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Thursday 31 December 2026"));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/night/2027-01-01&wide=412&line=38", "page02"), 200);
    CHECK(test, page_kit_says("Friday 1 January") && !page_kit_says("Friday 1 January 2027"));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/night/2026-12-31/money&wide=412&line=38", "page01"), 200);
    CHECK(test, page_kit_says("Money, Thu 31 December 2026"));
}

static uint32_t blocks_count_text(const char *haystack, const char *needle) {
    uint32_t count = 0;
    size_t len = strlen(needle);
    for (const char *place = strstr(haystack, needle); len > 0 && place != NULL; place = strstr(place + len, needle)) count++;
    return count;
}

static void blocks_check_no_empty(ctest_t *test, const char *target, uint32_t lines_of_room) {
    CHECK_EQ_U64(test, page_kit_get(target, "page02"), 200);
    CHECK_EQ_U64(test, blocks_count_text(page_kit_reply, "\"component\":\"Text\",\"text\":\"\""), lines_of_room);
    CHECK(test, !page_kit_says("\"title\":\"\"") && !page_kit_says("\"time_words\":\"\""));
    CHECK(test, !page_kit_says("\"words\":\"\""));
}

static void t_tonight_leads_once(ctest_t *test) {
    CHECK(test, page_kit_start(BLOCKS_LINKS) && page_kit_club());
    blocks_check_no_empty(test, BLOCKS_PAGES[0], 0);
    CHECK(test, page_kit_says("\"title\":\"Tonight\"") && page_kit_says("\"### Tonight\""));
    CHECK(test, page_kit_says("\"title\":\"Masks and Mirrors\""));
    CHECK(test, !page_kit_says("Tonight's event") && !page_kit_says("All about this night"));
    uint32_t leading = blocks_count_text(page_kit_reply, "\"what\":\"coming\",\"leads\":true");
    CHECK_EQ_U64(test, leading + blocks_count_text(page_kit_reply, "\"what\":\"running\",\"leads\":true"), 1);
}

static void t_no_page_has_empty_text(ctest_t *test) {
    static const char *const extra[] = {"/look?at=/bar&wide=412&line=38", "/look?at=/knowhow&wide=412&line=38"};
    CHECK(test, page_kit_start(BLOCKS_LINKS) && page_kit_club());
    for (size_t index = 1; index < BLOCKS_PAGE_COUNT; index++) blocks_check_no_empty(test, BLOCKS_PAGES[index], index == BLOCKS_NIGHT ? 1 : 0);
    for (size_t index = 0; index < sizeof extra / sizeof extra[0]; index++) blocks_check_no_empty(test, extra[index], 0);
}

static size_t blocks_bytes_of_facts(void) {
    size_t bytes = 0u;
    const char *line = page_kit_reply;
    while (*line != '\0') {
        size_t length = strcspn(line, "\n");
        const char *facts = strstr(line, "\"updateDataModel\":");
        if (facts != NULL && facts < line + length) bytes += length;
        line += length + (line[length] == '\n' ? 1u : 0u);
    }
    return bytes;
}

static void t_the_page_carries_its_documents_until_the_browser_keeps_them(ctest_t *test) {
    CHECK(test, page_kit_start(BLOCKS_LINKS) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=412&line=38", "page01"), 200);
    size_t bytes = strlen(page_kit_reply);
    CHECK(test, bytes > 0u);
    CHECK_EQ_U64(test, bytes <= BLOCKS_PAGE_BYTES ? BLOCKS_PAGE_BYTES : bytes, BLOCKS_PAGE_BYTES);
}

static void t_the_facts_of_the_page_stay_small(ctest_t *test) {
    CHECK(test, page_kit_start(BLOCKS_LINKS) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=412&line=38", "page01"), 200);
    size_t bytes = blocks_bytes_of_facts();
    CHECK(test, bytes > 0u);
    CHECK_EQ_U64(test, bytes <= BLOCKS_FACTS_BYTES ? BLOCKS_FACTS_BYTES : bytes, BLOCKS_FACTS_BYTES);
}

static void t_tonight_has_the_next_shift_at_the_right(ctest_t *test) {
    CHECK(test, page_kit_start(BLOCKS_ON) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=1200&line=80", "page02"), 200);
    CHECK(test, page_kit_says("\"_pair__main\",\"component\":\"Column\",\"weight\":2,\"children\":[\"_b1\",\"_b10\"]"));
    CHECK(test, page_kit_says("\"_pair__side\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b9\"]"));
    CHECK(test, !page_kit_says("\"_b9__rule\""));
}

static void t_nights_keeps_the_room_for_names_in_the_days(ctest_t *test) {
    CHECK(test, page_kit_start(BLOCKS_ON) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/nights&wide=1200&line=80", "page01"), 200);
    CHECK(test, page_kit_says("\"id\":\"_scroll\",\"component\":\"List\",\"weight\":21,") && !page_kit_says("_pair"));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/shifts&wide=1200&line=80", "page01"), 200);
    CHECK(test, page_kit_says("\"id\":\"_scroll\",\"component\":\"List\",\"weight\":18,"));
}

CTEST_SUITE("clubd_page_blocks", {"each_person_sees_what_is_open_to_them", t_each_person_sees_what_is_open_to_them},
            {"tonight_leads_once", t_tonight_leads_once},
            {"no_page_has_empty_text", t_no_page_has_empty_text},
            {"the_page_carries_its_documents_until_the_browser_keeps_them",
             t_the_page_carries_its_documents_until_the_browser_keeps_them},
            {"the_facts_of_the_page_stay_small", t_the_facts_of_the_page_stay_small},
            {"an_unknown_and_a_former_person_see_one_sentence", t_an_unknown_and_a_former_person_see_one_sentence},
            {"without_an_address_there_is_no_block_of_links", t_without_an_address_there_is_no_block_of_links},
            {"links_that_are_closed_leave_no_block", t_links_that_are_closed_leave_no_block},
            {"the_viewer_sees_open_columns_and_prices_only", t_the_viewer_sees_open_columns_and_prices_only},
            {"an_unknown_need_opens_no_page", t_an_unknown_need_opens_no_page},
            {"an_address_without_a_page_says_so", t_an_address_without_a_page_says_so},
            {"a_list_goes_on_behind_its_last_row", t_a_list_goes_on_behind_its_last_row},
            {"the_nights_that_are_over_can_be_reached", t_the_nights_that_are_over_can_be_reached},
            {"a_night_of_another_year_has_its_year_in_the_title", t_a_night_of_another_year_has_its_year_in_the_title},
            {"tonight_has_the_next_shift_at_the_right", t_tonight_has_the_next_shift_at_the_right},
            {"nights_keeps_the_room_for_names_in_the_days", t_nights_keeps_the_room_for_names_in_the_days})
