#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { FULL_TEXT_BYTES = 11406, BOOKED = 512, FIRST_START = 1796500800, APART = 3600, ASKED = 50 };

static const uint64_t full_text_hash = 630708814012868935u;

static const char golden_upcoming[] =
    "{\"now_utc\":\"2026-12-04T10:00:00Z\",\"count\":2,\"events\":[{\"name\":\"Spring social\",\"start_utc\":\"2026"
    "-12-05T20:00:00Z\",\"end_utc\":\"2026-12-06T02:00:00Z\",\"brand\":\"Party Hall\",\"kind\":\"social\",\"sold_ou"
    "t\":true,\"url\":\"https://events.example/e/spring\"},{\"name\":\"Odd \\\"night\\\"\",\"start_utc\":\"2026-12-"
    "06T21:00:00Z\",\"end_utc\":\"2026-12-07T03:00:00Z\",\"brand\":\"Garden Stage\",\"kind\":\"party\",\"sold_out"
    "\":false}]}";

static bool nights(void) {
    venue_calendar_entry *first;
    venue_calendar_entry *second;
    if (!vb_standard()) return false;
    first = vb_event(1, 1796500800, 1796522400, "Spring social");
    second = vb_event(2, 1796590800, 1796612400, "Odd \"night\"");
    if (first == NULL || second == NULL) return false;
    first->core.kind = 2;
    first->core.flags = 1;
    memcpy(first->slug, "spring", 6);
    second->core.brand = 2;
    return calendar_view_vb_publish() == EVTEST_OK;
}

static void t_the_text_of_upcoming_is_unchanged(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    CHECK(test, nights());
    vb_set_now(VB_NOON_DEC_4);
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    CHECK_EQ_STR(test, calendar_view_vb_text(), golden_upcoming);
}

static uint64_t hash_of(const char *text) {
    uint64_t hash = 1469598103934665603u;
    for (size_t place = 0; text[place] != 0; place++) hash = (hash ^ (unsigned char)text[place]) * 1099511628211u;
    return hash;
}

static bool full_book(void) {
    if (!vb_standard()) return false;
    for (unsigned number = 1; number <= BOOKED; number++) {
        int64_t start = FIRST_START + (int64_t)(BOOKED - number) * APART;
        venue_calendar_entry *entry = vb_event(number, start, start + APART, "A night with a rather long name that fills it");
        if (entry == NULL) return false;
        memcpy(entry->slug, "long-night-slug", 15);
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static void t_the_text_of_a_full_book_is_unchanged(ctest_t *test) {
    calendar_answered answered = vb_upcoming(ASKED, 0);
    CHECK(test, full_book());
    vb_set_now(VB_NOON_DEC_4);
    CHECK(test, vb_shows(&answered) && !vb_is_error());
    CHECK_EQ_U64(test, strlen(calendar_view_vb_text()), FULL_TEXT_BYTES);
    CHECK_EQ_U64(test, hash_of(calendar_view_vb_text()), full_text_hash);
}

CTEST_SUITE("calendar_view_upcoming_rows", {"the_text_of_upcoming_is_unchanged", t_the_text_of_upcoming_is_unchanged},
            {"the_text_of_a_full_book_is_unchanged", t_the_text_of_a_full_book_is_unchanged})
