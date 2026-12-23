#include <string.h>

#include "apps/club/app/tests/club_life_day.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum { TOLD_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES, TOLD_ROW = 1024, TOLD_FEW_ALERTS = 3, TOLD_CHANGED = 2 };

static const char told_other_form[] =
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":3,\"channel\":3,\"parts\":[],\"date_style\":\"short\","
    "\"image_max\":1,\"variants\":[\"landscape-text\"]";
static char told_row[TOLD_ROW];

static void told_open(ctest_t *test) {
    CHECK(test, club_life_start(TOLD_HAS));
    CHECK(test, club_life_day_one());
}

static const char *told_row_of(const char *arguments, uint32_t number) {
    char post[CLUB_LIFE_POST_CHARS];
    const char *found;
    size_t length;
    told_row[0] = '\0';
    if (!club_life_day_post(number, post) || !club_life_call("posting", arguments)) return told_row;
    found = strstr(club_life_reply(), post);
    if (found == NULL) return told_row;
    length = strcspn(found, "\\");
    if (length >= sizeof told_row) length = sizeof told_row - 1u;
    memcpy(told_row, found, length);
    told_row[length] = '\0';
    return told_row;
}

static void club_life_told_a_missing_picture_is_told_on_the_first_day(ctest_t *test) {
    uint32_t rows = 0;
    told_open(test);
    CHECK(test, strstr(told_row_of("\"action\":\"waiting\"", CLUB_LIFE_DAY_NO_PICTURE), "picture") != NULL);
    CHECK(test, strstr(told_row, "action=approve") == NULL);
    CHECK(test, strstr(told_row_of("\"action\":\"where\",\"event_id\":\"e1000000000000000000000000000007\"", CLUB_LIFE_DAY_NO_PICTURE),
                       "picture") != NULL);
    CHECK(test, club_life_day_show(CLUB_LIFE_DAY_NO_PICTURE));
    CHECK(test, strstr(club_life_reply(), "picture") != NULL);
    CHECK(test, club_life_list_count("alerts", "picture", &rows));
    CHECK(test, rows > 0u);
    CHECK(test, strstr(told_row_of("\"action\":\"waiting\"", 1), "picture") == NULL);
}

static void club_life_told_a_picture_in_the_calendar_repairs_it(ctest_t *test) {
    club_order_words words;
    told_open(test);
    CHECK(test, !club_life_day_approve(CLUB_LIFE_DAY_NO_PICTURE));
    words = (club_order_words){.name = "Night 07", .short_en = "", .short_bg = "", .dress_en = "", .dress_bg = "",
                               .variant = "google", .picture = "found.webp"};
    words.start_utc = club_life_day_start_of(CLUB_LIFE_DAY_NO_PICTURE);
    words.end_utc = words.start_utc + CLUB_LIFE_HOUR_S;
    club_order_world_words(CLUB_LIFE_DAY_NO_PICTURE, &words);
    CHECK(test, club_life_day_sync());
    CHECK(test, strstr(told_row_of("\"action\":\"waiting\"", CLUB_LIFE_DAY_NO_PICTURE), "action=approve") != NULL);
    CHECK(test, club_life_day_approve(CLUB_LIFE_DAY_NO_PICTURE));
}

static void club_life_told_a_stale_post_is_counted(ctest_t *test) {
    told_open(test);
    CHECK(test, club_life_day_approve(TOLD_CHANGED));
    CHECK(test, club_life_call("posting", told_other_form) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK(test, strstr(told_row_of("\"action\":\"waiting\"", TOLD_CHANGED), "stale") != NULL);
    CHECK(test, club_life_told("\"action\":\"waiting_all\"", "stale"));
    CHECK(test, strstr(club_life_reply(), "stale count=0") == NULL);
}

static void club_life_told_many_drafts_are_few_alerts(ctest_t *test) {
    uint32_t rows = 0;
    told_open(test);
    CHECK(test, club_life_list_count("alerts", "alert kind=", &rows));
    CHECK(test, rows > 0u && rows <= TOLD_FEW_ALERTS);
}

static void club_life_told_a_draft_names_its_planned_time(ctest_t *test) {
    told_open(test);
    CHECK(test, club_life_day_show(1));
    CHECK(test, strstr(club_life_reply(), "12:00") != NULL);
    CHECK(test, strstr(club_life_reply(), "19 January 2027") != NULL || strstr(club_life_reply(), "2027-01-19") != NULL);
}

static void club_life_told_the_nearest_event_stands_first(ctest_t *test) {
    const char *first;
    told_open(test);
    CHECK(test, club_life_day_approve(1));
    CHECK(test, club_life_told("\"action\":\"waiting\"", "title=Night 02"));
    first = strstr(club_life_reply(), "title=Night 01");
    CHECK(test, first != NULL && first < strstr(club_life_reply(), "title=Night 02"));
}

CTEST_SUITE("club_life_told",
            {"a_missing_picture_is_told_on_the_first_day", club_life_told_a_missing_picture_is_told_on_the_first_day},
            {"a_picture_in_the_calendar_repairs_it", club_life_told_a_picture_in_the_calendar_repairs_it},
            {"a_stale_post_is_counted", club_life_told_a_stale_post_is_counted},
            {"many_drafts_are_few_alerts", club_life_told_many_drafts_are_few_alerts},
            {"a_draft_names_its_planned_time", club_life_told_a_draft_names_its_planned_time},
            {"the_nearest_event_stands_first", club_life_told_the_nearest_event_stands_first})
