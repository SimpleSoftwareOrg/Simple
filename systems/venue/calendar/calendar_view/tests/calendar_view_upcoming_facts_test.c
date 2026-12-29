#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum { FACTS_ROWS = 10, FACTS_HOUR = 3600, FACTS_START = 1796500800 };

static calendar_view_kit_reply facts_reply;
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
    CHECK(test, facts_end("2027-03-27 22:00:00", "2027-03-28 07:00:00", "\"night_day\":20904,", "\"end_at\":1806206400,"));
    CHECK(test, facts_end("2027-10-30 22:00:00", "2027-10-31 04:00:00", "\"night_day\":21121,", "\"end_at\":1824948000,"));
    CHECK(test, facts_end("2026-12-31 22:00:00", "2027-01-01 00:00:00", "\"night_day\":20818,", "\"end_at\":1798754400,"));
}

CTEST_SUITE("calendar_view_upcoming_facts",
            {"a_sold_out_night_of_a_series_says_so", t_a_sold_out_night_of_a_series_says_so},
            {"a_night_without_name_kind_or_series_says_so", t_a_night_without_name_kind_or_series_says_so},
            {"only_a_published_night_is_a_coming_one", t_only_a_published_night_is_a_coming_one},
            {"the_end_is_the_moment_the_clock_of_the_venue_shows", t_the_end_is_the_moment_the_clock_of_the_venue_shows})
