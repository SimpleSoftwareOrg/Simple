#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { FULL_TEXT_BYTES = 23764, CALENDAR_NIGHTS = 200, BOOKED = 704, ID_TEXT = 40 };

static const uint64_t full_text_hash = 11345157737949305845u;

static const char golden_mine[] =
    "4 upcoming shifts for Sam Sample (#2).\n"
    "2026-12-04 Fri 21:00-06:00 | barman 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 70.00"
    " | overlaps\n"
    "2026-12-04 Fri 21:30-05:00 | host 1 | Velvet Friday | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 | EUR 65.00 |"
    " note: guest list | overlaps\n"
    "2026-12-04 Fri 23:00-03:00 | door 1 | Late Lounge (cancelled) | event 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 | E"
    "UR 60.00 | overlaps\n"
    "2026-12-06 Sun 18:00-22:00 | security 1 | Quiet Sunday | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00 | no pay\n"
    "1 more on events no longer in the calendar:\n"
    "(no date) | barman 1 | (removed from the calendar) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | EUR 70.00\n";

static bool cancelled_lounge(void) {
    vb_event_spec lounge = {VB_LOUNGE, "2026-12-04", 23, 0, 240, "Late Lounge", NULL, 3};
    return view_shifts_vb_event(&lounge);
}

static bool crew(void) {
    vb_row_spec barman = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec host = {VB_FRI, VB_HOST, 1, 0, VB_SAM};
    vb_row_spec door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec guard = {VB_SUN, VB_SECURITY, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec gone = {VB_FRI2, VB_BARMAN, 1, 0, VB_SAM};
    return vb_scene() && vb_row(&barman) && vb_row(&host) && vb_note(VB_FRI, VB_HOST, 1, "guest list") &&
           vb_row(&door) && vb_row(&guard) && vb_row(&gone) && vb_drop_event(VB_FRI2) &&
           cancelled_lounge() && vb_publish();
}

static uint64_t hash_of(const char *text) {
    uint64_t hash = 1469598103934665603u;
    for (size_t place = 0; text[place] != 0; place++) hash = (hash ^ (unsigned char)text[place]) * 1099511628211u;
    return hash;
}

static bool full_book(void) {
    char text[ID_TEXT];
    if (!vb_scene()) return false;
    for (unsigned number = 1; number <= BOOKED; number++) {
        vb_event_spec event = {text, "2027-01-05", 22, 0, 420, "A night with a rather long name that fills it", VB_VELVET, 0};
        vb_row_spec row = {text, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
        (void)snprintf(text, sizeof text, "d1000000-0000-4000-8000-000000000%03u", number);
        if (number <= CALENDAR_NIGHTS && !view_shifts_vb_event(&event)) return false;
        if (!vb_row(&row)) return false;
    }
    return vb_publish();
}

static staff_answered_shifts mine_of(uint32_t caller) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_READ);
    answered.call.ticket.person = caller;
    return answered;
}

static void t_the_text_of_my_shifts_is_unchanged(ctest_t *test) {
    staff_answered_shifts answered = mine_of(VB_SAM);
    bool is_error = true;
    CHECK(test, crew());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    CHECK_EQ_STR(test, vb_text(&is_error), golden_mine);
    CHECK(test, !is_error);
}

static void t_the_text_of_a_full_book_is_unchanged(ctest_t *test) {
    staff_answered_shifts answered = mine_of(VB_SAM);
    bool is_error = true;
    CHECK(test, full_book());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    CHECK_EQ_U64(test, strlen(vb_text(&is_error)), FULL_TEXT_BYTES);
    CHECK_EQ_U64(test, hash_of(vb_text(&is_error)), full_text_hash);
}

CTEST_SUITE("view_shifts_mine_rows", {"the_text_of_my_shifts_is_unchanged", t_the_text_of_my_shifts_is_unchanged},
            {"the_text_of_a_full_book_is_unchanged", t_the_text_of_a_full_book_is_unchanged})
