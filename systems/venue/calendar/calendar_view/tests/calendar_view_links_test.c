#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum { LINKS_EVENTS = 8, LINKS_ROUNDS = 400, LINKS_HOUR = 3600, LINKS_DAY = 86400, LINKS_ID = 36, LINKS_DATE = 10 };

static calendar_view_kit_reply links_coming;
static calendar_view_kit_reply links_night;
static _Alignas(16) calendar_view_scratch links_scratch;
static char links_list[65536];
static uint32_t links_state = 12345u;

static const char *const links_bases[] = {"2026-12-28 00:00:00", "2027-03-26 00:00:00", "2027-10-29 00:00:00"};

static int64_t links_draw(uint32_t bound) {
    links_state = links_state * 1103515245u + 12345u;
    return (links_state >> 8) % bound;
}

static bool links_book(int64_t base) {
    unsigned count = 1u + (unsigned)links_draw(LINKS_EVENTS);
    if (!vb_standard()) return false;
    for (unsigned number = 1; number <= count; number++) {
        int64_t start = base + links_draw(6 * 48) * (LINKS_HOUR / 2);
        int64_t end = start + (1 + links_draw(72)) * LINKS_HOUR;
        if (vb_event(number, start, end, "Drawn") == NULL) return false;
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static bool links_opens(const char *date, const char *identity, int64_t now_utc) {
    calendar_view_night_read read = {.calendar = vb_staged(), .scratch = &links_scratch, .now_utc = now_utc};
    char wanted[LINKS_ID + 8] = "\"id\":\"";
    if (!eutime_day_from_text((core_str_t){date, LINKS_DATE}, &read.night)) return false;
    if (!calendar_view_night_collect(&read, links_night.place, sizeof links_night.place, &links_night.bytes)) return false;
    memcpy(wanted + 6, identity, LINKS_ID);
    return calendar_view_kit_holds(calendar_view_kit_written(&links_night, &calendar_view_night_table), wanted);
}

static bool links_coming_at(int64_t now_utc) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &links_scratch, .now_utc = now_utc,
                                        .rows = LINKS_EVENTS};
    if (!calendar_view_upcoming_collect(&read, links_coming.place, sizeof links_coming.place, &links_coming.bytes)) {
        return false;
    }
    const char *shown = calendar_view_kit_written(&links_coming, &calendar_view_upcoming_table);
    size_t length = strlen(shown);
    if (length >= sizeof links_list) return false;
    memcpy(links_list, shown, length + 1);
    return true;
}

static unsigned links_followed(int64_t now_utc, unsigned *broken) {
    unsigned followed = 0;
    for (const char *row = strstr(links_list, "{\"event\":\""); row != NULL; row = strstr(row + 1, "{\"event\":\"")) {
        const char *link = strstr(row, "\"to\":\"night:");
        if (link == NULL || !links_opens(link + 12, row + 10, now_utc)) (*broken)++;
        followed++;
    }
    return followed;
}

static void t_every_coming_link_opens_a_night_that_has_the_event(ctest_t *test) {
    unsigned followed = 0;
    unsigned broken = 0;
    for (unsigned round = 0; round < LINKS_ROUNDS; round++) {
        int64_t base = calendar_view_kit_local(links_bases[round % 3u]);
        int64_t now_utc = base + links_draw(10 * 48) * (LINKS_HOUR / 2);
        if (!links_book(base) || !links_coming_at(now_utc)) broken++;
        followed += links_followed(now_utc, &broken);
    }
    CHECK_EQ_U64(test, broken, 0);
    CHECK(test, followed > LINKS_ROUNDS);
}

static bool links_book_of_any_status(int64_t base) {
    if (!links_book(base)) return false;
    for (size_t index = 0; index < LINKS_EVENTS; index++) {
        venue_calendar_entry *entry = &vb_staged()->events[index];
        if (entry->used != 0) entry->core.status = (uint8_t)links_draw(5);
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static unsigned links_of_the_start(int64_t now_utc, unsigned *broken) {
    char identity[LINKS_ID + 1];
    char date[LINKS_DATE + 1];
    unsigned followed = 0;
    for (size_t index = 0; index < LINKS_EVENTS; index++) {
        const venue_calendar_entry *entry = &vb_staged()->events[index];
        if (entry->used == 0) continue;
        int32_t night = words_shown_day(entry->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
        (void)words_uuid_text(entry->core.event_id, identity, LINKS_ID);
        (void)words_date_text(night, date, LINKS_DATE);
        if (!links_opens(date, identity, now_utc)) (*broken)++;
        followed++;
    }
    return followed;
}

static void t_the_night_of_a_start_has_the_event_whatever_the_hour_and_state(ctest_t *test) {
    unsigned followed = 0;
    unsigned broken = 0;
    for (unsigned round = 0; round < LINKS_ROUNDS; round++) {
        int64_t base = calendar_view_kit_local(links_bases[round % 3u]);
        int64_t now_utc = base + links_draw(10 * 48) * (LINKS_HOUR / 2);
        if (!links_book_of_any_status(base)) broken++;
        followed += links_of_the_start(now_utc, &broken);
    }
    CHECK_EQ_U64(test, broken, 0);
    CHECK(test, followed > LINKS_ROUNDS);
}

CTEST_SUITE("calendar_view_links",
            {"the_night_of_a_start_has_the_event_whatever_the_hour_and_state",
             t_the_night_of_a_start_has_the_event_whatever_the_hour_and_state},
            {"every_coming_link_opens_a_night_that_has_the_event", t_every_coming_link_opens_a_night_that_has_the_event})
