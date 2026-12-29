#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum { FACTS_ROWS = 10, FACTS_HOUR = 3600, FACTS_START = 1796500800 };

static calendar_view_kit_reply facts_reply;
static calendar_view_kit_reply facts_without;
static _Alignas(16) calendar_view_scratch facts_scratch;

static const char *facts_written_at(int64_t now_utc) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &facts_scratch, .now_utc = now_utc, .rows = FACTS_ROWS};
    if (!calendar_view_upcoming_collect(&read, facts_reply.place, sizeof facts_reply.place, &facts_reply.bytes)) {
        return "not collected";
    }
    return calendar_view_kit_written(&facts_reply, &calendar_view_upcoming_table);
}

static const char *facts_written(void) {
    if (calendar_view_vb_publish() != EVTEST_OK) return "not published";
    return facts_written_at(FACTS_START - FACTS_HOUR);
}

static venue_calendar_entry *facts_one(void) {
    if (!vb_standard()) return NULL;
    return vb_event(1, FACTS_START, FACTS_START + FACTS_HOUR, "The one");
}

static void t_a_sold_out_night_of_a_series_says_so(ctest_t *test) {
    venue_calendar_entry *entry = facts_one();
    CHECK(test, entry != NULL && vb_series(1, "Deep House") && vb_link(1, 1));
    entry->core.flags = 1;
    entry->core.kind = 3;
    const char *shown = facts_written();
    CHECK(test, calendar_view_kit_holds(shown, "\"kind\":\"class\",\"series\":\"Deep House\",\"state\":\"sold_out\""));
}

static void t_a_night_without_name_kind_or_series_says_so(ctest_t *test) {
    venue_calendar_entry *entry = vb_standard() ? vb_event(1, FACTS_START, FACTS_START + FACTS_HOUR, "") : NULL;
    CHECK(test, entry != NULL);
    entry->core.kind = 0;
    const char *shown = facts_written();
    CHECK(test, calendar_view_kit_holds(shown, "\"title\":null,\"title_short\":null,\"kind\":null,\"series\":null"));
    CHECK(test, calendar_view_kit_holds(shown, "\"state\":\"open\""));
}

static bool facts_of_status(uint8_t status) {
    venue_calendar_entry *entry = facts_one();
    if (entry == NULL) return false;
    entry->core.status = status;
    return calendar_view_kit_holds(facts_written(), "The one");
}

static void t_only_a_published_night_is_a_coming_one(ctest_t *test) {
    CHECK(test, facts_of_status(1));
    CHECK(test, !facts_of_status(0) && !facts_of_status(2));
    CHECK(test, !facts_of_status(3) && !facts_of_status(4));
}

static bool facts_end(const char *start, const char *end, const char *day, const char *moment) {
    int64_t first = calendar_view_kit_local(start);
    if (!vb_standard() || vb_event(1, first, calendar_view_kit_local(end), "The one") == NULL) return false;
    if (calendar_view_vb_publish() != EVTEST_OK) return false;
    const char *written = facts_written_at(first - FACTS_HOUR);
    return calendar_view_kit_holds(written, day) && calendar_view_kit_holds(written, moment);
}

static void t_the_end_is_the_moment_the_clock_of_the_venue_shows(ctest_t *test) {
    CHECK(test, facts_end("2027-03-27 22:00:00", "2027-03-28 07:00:00", "\"night_day\":\"2027-03-27\",", "\"end_at\":\"2027-03-28T07:00\","));
    CHECK(test, facts_end("2027-10-30 22:00:00", "2027-10-31 04:00:00", "\"night_day\":\"2027-10-30\",", "\"end_at\":\"2027-10-31T04:00\","));
    CHECK(test, facts_end("2026-12-31 22:00:00", "2027-01-01 00:00:00", "\"night_day\":\"2026-12-31\",", "\"end_at\":\"2027-01-01T00:00\","));
}

static bool facts_block(calendar_view_kit_reply *reply, uint8_t days) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &facts_scratch, .now_utc = FACTS_START - FACTS_HOUR, .rows = 1, .days = days};
    return calendar_view_upcoming_collect(&read, reply->place, sizeof reply->place, &reply->bytes);
}

static bool facts_open_book(void) {
    static const int32_t hours[] = {-240, -120, 0, 48, 96};
    if (!vb_standard()) return false;
    for (unsigned index = 0; index < sizeof hours / sizeof hours[0]; index++) {
        int64_t start = FACTS_START + (int64_t)hours[index] * FACTS_HOUR;
        if (vb_event(index + 1u, start, start + FACTS_HOUR, "Told") == NULL) return false;
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static bool facts_add_untold(uint8_t status) {
    static const int32_t hours[] = {-200, -100, 1, 24, 72, 500};
    for (unsigned index = 0; index < sizeof hours / sizeof hours[0]; index++) {
        int64_t start = FACTS_START + (int64_t)hours[index] * FACTS_HOUR;
        venue_calendar_entry *entry = vb_event(index + 20u, start, start + FACTS_HOUR, "Not told");
        if (entry == NULL) return false;
        entry->core.status = status;
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static void facts_same_with(ctest_t *test, uint8_t status, uint8_t days) {
    CHECK(test, facts_open_book() && facts_block(&facts_without, days));
    CHECK(test, facts_add_untold(status) && facts_block(&facts_reply, days));
    CHECK_EQ_U64(test, facts_reply.bytes, facts_without.bytes);
    CHECK(test, facts_without.bytes > 0 && memcmp(facts_reply.place, facts_without.place, facts_without.bytes) == 0);
}

static void t_nobody_can_tell_that_an_untold_night_waits(ctest_t *test) {
    static const uint8_t untold[] = {0, 3, 4};
    for (unsigned index = 0; index < sizeof untold; index++) {
        for (uint8_t days = CALENDAR_VIEW_EVERY_DAY; days <= CALENDAR_VIEW_PAST_DAYS; days++) facts_same_with(test, untold[index], days);
    }
    CHECK(test, facts_open_book() && facts_block(&facts_without, CALENDAR_VIEW_LATER_DAYS));
    CHECK(test, facts_add_untold(1) && facts_block(&facts_reply, CALENDAR_VIEW_LATER_DAYS));
    CHECK(test, memcmp(facts_reply.place, facts_without.place, facts_without.bytes) != 0);
}

CTEST_SUITE("calendar_view_upcoming_facts",
            {"a_sold_out_night_of_a_series_says_so", t_a_sold_out_night_of_a_series_says_so},
            {"a_night_without_name_kind_or_series_says_so", t_a_night_without_name_kind_or_series_says_so},
            {"only_a_published_night_is_a_coming_one", t_only_a_published_night_is_a_coming_one},
            {"the_end_is_the_moment_the_clock_of_the_venue_shows", t_the_end_is_the_moment_the_clock_of_the_venue_shows},
            {"nobody_can_tell_that_an_untold_night_waits", t_nobody_can_tell_that_an_untold_night_waits})
