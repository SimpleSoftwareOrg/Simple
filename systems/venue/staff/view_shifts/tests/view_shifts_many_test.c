#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { AHEAD = 100, ID_TEXT = 37 };

static bool planned_events(const char *series, const char *month) {
    char identity[ID_TEXT];
    char date[11];
    for (unsigned number = 0; number < AHEAD; number++) {
        vb_event_spec event = {identity, date, 10 + (int32_t)(number / 28u) * 3, 0, 60, "Planned", series, 0};
        (void)snprintf(identity, sizeof identity, "%08x-0000-4000-8000-000000000000", AHEAD - number);
        (void)snprintf(date, sizeof date, "%s-%02u", month, number % 28u + 1u);
        if (!view_shifts_vb_event(&event)) return false;
    }
    return true;
}

static staff_answered_shifts velvet_set(void) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_SET_DEFAULT_SHIFTS, STAFF_OUTCOME_CHANGED);
    vb_on_series(&answered, VB_VELVET);
    return answered;
}

static void t_events_of_other_series_do_not_hide_the_followers(ctest_t *test) {
    staff_answered_shifts set = velvet_set();
    vb_event_spec third = {"6f000000-0000-4000-8000-000000000001", "2027-03-05", 22, 0, 420, "Velvet Friday", VB_VELVET, 0};
    CHECK(test, vb_scene() && planned_events(VB_QUIET, "2027-01") && view_shifts_vb_event(&third) && vb_publish());
    CHECK(test, vb_contains(&set, "\n3 planned events of this series follow it.\n"));
}

static void t_all_the_events_of_the_series_are_counted(ctest_t *test) {
    staff_answered_shifts set = velvet_set();
    CHECK(test, vb_scene() && planned_events(VB_VELVET, "2027-01") && vb_publish());
    CHECK(test, vb_contains(&set, "\n102 planned events of this series follow it.\n"));
}

static void t_a_kept_shift_on_the_last_event_is_listed(ctest_t *test) {
    static const shifts_line smaller[] = {{VB_BARMAN, 1, -60, 60}, {VB_SECURITY, 2, -15, 0}};
    staff_answered_shifts set = velvet_set();
    vb_event_spec last = {"6f000000-0000-4000-8000-000000000001", "2027-03-05", 22, 0, 420, "Velvet Friday", VB_VELVET, 0};
    vb_row_spec row = {last.event, VB_BARMAN, 2, 0, VB_SAM};
    CHECK(test, vb_scene() && planned_events(VB_VELVET, "2027-01") && view_shifts_vb_event(&last));
    CHECK(test, vb_row_timed(&row, -60, 60, SHIFTS_NO_PAY));
    CHECK(test, vb_defaults(VB_VELVET, smaller, 2, vb_local("2026-12-01", 12, 0)) && vb_publish());
    CHECK(test, vb_contains(&set, "\n103 planned events of this series follow it.\nKept outside the set:\n"
                                  "  2027-03-05 | Velvet Friday | event 6f000000-0000-4000-8000-000000000001 | barman 2 | Sam Sample (#2)\n"));
}

static void t_kept_shifts_come_by_start_and_then_by_event(ctest_t *test) {
    static const shifts_line smaller[] = {{VB_BARMAN, 1, -60, 60}};
    staff_answered_shifts set = velvet_set();
    vb_event_spec second = {"6f000000-0000-4000-8000-000000000002", "2027-03-05", 22, 0, 420, "Second", VB_VELVET, 0};
    vb_event_spec first = {"6f000000-0000-4000-8000-000000000001", "2027-03-05", 22, 0, 420, "First", VB_VELVET, 0};
    vb_event_spec early = {"6f000000-0000-4000-8000-000000000003", "2027-03-05", 20, 0, 420, "Early", VB_VELVET, 0};
    vb_row_spec rows[] = {{second.event, VB_BARMAN, 2, 0, VB_SAM}, {first.event, VB_BARMAN, 2, 0, VB_SAM}, {early.event, VB_BARMAN, 2, 0, VB_SAM}};
    CHECK(test, vb_scene() && view_shifts_vb_event(&second) && view_shifts_vb_event(&first) && view_shifts_vb_event(&early));
    for (size_t index = 0; index < 3; index++) CHECK(test, vb_row_timed(&rows[index], -60, 60, SHIFTS_NO_PAY));
    CHECK(test, vb_defaults(VB_VELVET, smaller, 1, vb_local("2026-12-01", 12, 0)) && vb_publish());
    CHECK(test, vb_contains(&set, "Kept outside the set:\n"
                                  "  2027-03-05 | Early | event 6f000000-0000-4000-8000-000000000003 | barman 2 | Sam Sample (#2)\n"
                                  "  2027-03-05 | First | event 6f000000-0000-4000-8000-000000000001 | barman 2 | Sam Sample (#2)\n"
                                  "  2027-03-05 | Second | event 6f000000-0000-4000-8000-000000000002 | barman 2 | Sam Sample (#2)\n"));
}

CTEST_SUITE("view_shifts_many",
            {"events_of_other_series_do_not_hide_the_followers", t_events_of_other_series_do_not_hide_the_followers},
            {"all_the_events_of_the_series_are_counted", t_all_the_events_of_the_series_are_counted},
            {"a_kept_shift_on_the_last_event_is_listed", t_a_kept_shift_on_the_last_event_is_listed},
            {"kept_shifts_come_by_start_and_then_by_event", t_kept_shifts_come_by_start_and_then_by_event})
