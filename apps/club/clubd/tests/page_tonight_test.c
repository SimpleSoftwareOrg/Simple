#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

static const char NO_NIGHT[] = "\"No night is planned for tonight.\"";
static const char NOTHING_MORE[] = "\"Nothing more is planned for tonight.\"";
static const int64_t FRIDAY_21_30_00 = 1800041400;
static const int64_t SATURDAY_01_29_00 = 1800055740;
static const int64_t SATURDAY_01_30_00 = 1800055800;
static const int64_t SATURDAY_01_31_00 = 1800055860;
static const int64_t SATURDAY_06_59_00 = 1800075540;
static const int64_t SATURDAY_07_00_00 = 1800075600;
static const uint64_t KEPT_LIMIT = 24576;
static const uint64_t ONE_MENU_ENTRY_KEPT = 335;
static const char LONG_SHEET[] = "https://sheet.example.org/"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char LINKS_BEFORE[] = "PAGE_BLOCKS=on\nPAGE_NOTE=Practice run\n"
    "PAGE_LINKS=keys:owner=https://keys.example.org;staff:everyone=https://staff.example.org;shift_sheet=";
static const char LINKS_AFTER[] = ";site=https://www.example.org\n";

static bool tonight_only(void) {
    static const char *const nights[] = {"Night A"};
    if (!page_kit_start("")) return false;
    keys_kit_sent.nights = nights;
    keys_kit_sent.events = 1;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, 30000) == HOSTSIM_RUNNING;
}

static bool tonight_at(int64_t utc_seconds) {
    hostsim_wall_set(&clubd_kit_sim, utc_seconds);
    return page_kit_get(page_kit_first, "page02") == 200;
}

static bool tonight_says_only(const char *said, const char *other) {
    return page_kit_says(said) && !page_kit_says(other);
}

static void t_after_the_last_night_of_the_evening_nothing_more_is_planned(ctest_t *test) {
    CHECK(test, tonight_only());
    CHECK(test, tonight_at(SATURDAY_01_29_00) && tonight_says_only("Night A", NOTHING_MORE));
    CHECK(test, !page_kit_says(NO_NIGHT));
    CHECK(test, tonight_at(SATURDAY_01_30_00) && tonight_says_only(NOTHING_MORE, NO_NIGHT));
    CHECK(test, !page_kit_says("Night A"));
    CHECK(test, tonight_at(SATURDAY_06_59_00) && tonight_says_only(NOTHING_MORE, NO_NIGHT));
}

static void t_a_day_without_a_night_says_that_none_is_planned(ctest_t *test) {
    CHECK(test, tonight_only());
    CHECK(test, tonight_at(SATURDAY_07_00_00) && page_kit_says(NO_NIGHT));
    CHECK(test, !page_kit_says(NOTHING_MORE) && !page_kit_says("Night A"));
}

static void t_a_running_shift_is_your_shift(ctest_t *test) {
    CHECK(test, page_kit_start("") && page_kit_club());
    CHECK(test, tonight_at(FRIDAY_21_30_00) && page_kit_says("\"Your shift: ${day_words}, "));
    CHECK(test, page_kit_says("\"next\":{\"rows\":[{\"day_words\":\"Tonight, Fri 15 Jan\""));
    CHECK(test, tonight_at(SATURDAY_01_29_00) && page_kit_says("\"next\":{\"rows\":[{\"day_words\":\"Tonight, Fri 15 Jan\""));
    CHECK(test, tonight_at(SATURDAY_01_31_00) && page_kit_says("\"next\":{\"rows\":[{\"day_words\":\"Sun 17 Jan\""));
}

static void t_a_first_page_with_the_next_nights_is_answered(ctest_t *test) {
    CHECK(test, page_kit_start("") && page_kit_club());
    CHECK(test, tonight_at(FRIDAY_21_30_00) && page_kit_says("Coming nights") && page_kit_says("Sun 17 Jan"));
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page01"), 200);
    CHECK(test, page_kit_says("Coming nights"));
}

static bool tonight_with_the_longest_address(void) {
    static char config[sizeof LINKS_BEFORE + sizeof LONG_SHEET + sizeof LINKS_AFTER];
    (void)snprintf(config, sizeof config, "%s%s%s", LINKS_BEFORE, LONG_SHEET, LINKS_AFTER);
    return page_kit_start(config) && page_kit_club();
}

static uint64_t tonight_kept(void) {
    const char *place = strstr(page_kit_reply, "\"weight\":[");
    for (int comma = 0; place != NULL && comma < 3; comma++) place = strchr(place + 1, ',');
    return place == NULL ? 0 : strtoull(place + 1, NULL, 10);
}

static bool tonight_after_the_next_three(char *target, size_t room) {
    static const char name[] = "\"after\":\"";
    const char *place = strstr(page_kit_reply, name);
    if (place == NULL) return false;
    place += sizeof name - 1u;
    int written = snprintf(target, room, "/look?at=/?after=b6.%.*s&wide=1600&line=80", (int)strcspn(place, "\""), place);
    return written > 0 && (size_t)written < room;
}

static void t_the_owners_longest_first_page_has_room_for_one_more_menu_entry(ctest_t *test) {
    static char longer[256];
    CHECK(test, tonight_with_the_longest_address());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=1600&line=80", "page01"), 200);
    uint64_t first = tonight_kept();
    CHECK(test, page_kit_says("Coming nights") && page_kit_says(LONG_SHEET));
    CHECK(test, tonight_after_the_next_three(longer, sizeof longer));
    CHECK_EQ_U64(test, page_kit_get(longer, "page01"), 200);
    CHECK(test, !page_kit_says("too long for this page now."));
    CHECK(test, first > 0 && tonight_kept() >= first);
    CHECK(test, tonight_kept() + ONE_MENU_ENTRY_KEPT <= KEPT_LIMIT);
}

CTEST_SUITE("clubd_page_tonight",
            {"after_the_last_night_of_the_evening_nothing_more_is_planned", t_after_the_last_night_of_the_evening_nothing_more_is_planned},
            {"a_day_without_a_night_says_that_none_is_planned", t_a_day_without_a_night_says_that_none_is_planned},
            {"a_running_shift_is_your_shift", t_a_running_shift_is_your_shift},
            {"a_first_page_with_the_next_nights_is_answered", t_a_first_page_with_the_next_nights_is_answered},
            {"the_longest_page_has_room_for_a_menu_entry", t_the_owners_longest_first_page_has_room_for_one_more_menu_entry})
