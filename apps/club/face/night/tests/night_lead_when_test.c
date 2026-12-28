#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

static night_kit_buf when_cal;
static night_kit_buf when_shifts;
static night_kit_buf when_running;
static night_kit_buf when_out;
static venue_calendar_calendar when_copy;
static calendar_view_scratch when_scratch;

static uint32_t when_count_text(const char *haystack, const char *needle) {
    uint32_t count = 0;
    size_t len = strlen(needle);
    const char *cursor = haystack;
    while (len > 0 && (cursor = strstr(cursor, needle)) != NULL) {
        count += 1u;
        cursor += 1;
    }
    return count;
}

static bool when_collect_running(const char *now) {
    calendar_view_upcoming_read read = {.calendar = &when_copy, .scratch = &when_scratch,
                                        .now_utc = night_kit_local(now), .rows = CALENDAR_VIEW_LIMIT_MAX};
    return calendar_view_upcoming_collect(&read, when_running.place, sizeof when_running.place, &when_running.bytes);
}

static const char *when_run(uint8_t running_state, const char *now, bool has_now) {
    rows_data cal_data;
    rows_data shift_data;
    rows_data run_data;
    bool run_open = running_state == NIGHT_READ &&
                    rows_data_open(&run_data, when_running.place, when_running.bytes, &calendar_view_upcoming_table);
    if (!night_kit_open_cal(&when_cal, &cal_data) || !night_kit_open_shifts(&when_shifts, &shift_data)) return "bad";
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .running = run_open ? &run_data : NULL,
                     .lead_now_utc = has_now ? night_kit_local(now) : 0, .calendar_state = NIGHT_READ,
                     .shifts_state = NIGHT_READ, .running_state = running_state, .has_lead_now = has_now};
    if (!night_kit_run_join(&ask, &when_out) || !night_kit_check_sound(&when_out)) return "bad";
    return night_kit_to_json(&when_out);
}

static bool when_seed_single(const night_kit_event_spec *spec, const char *night, const char *now, bool with_shift) {
    night_kit_shift_spec shift = {spec->number, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    memset(&when_copy, 0, sizeof when_copy);
    when_copy.events[0] = *night_kit_add_event(spec);
    when_copy.n_events = 1;
    if (with_shift) night_kit_add_shift(&shift);
    return night_kit_collect_cal(night, now, &when_cal) &&
           night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, night, now, &when_shifts) &&
           when_collect_running(now);
}

static void t_it_opens_in_two_hours_and_forty_minutes(ctest_t *test) {
    night_kit_event_spec spec = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 1, 0, {0}};
    static const struct {
        const char *now;
        const char *opens;
    } cases[5] = {
        {"2027-01-16 19:20:00", "\"opens\":\"Opens in 2 h 40 min\""},
        {"2027-01-16 20:00:00", "\"opens\":\"Opens in 2 h\""},
        {"2027-01-16 21:20:00", "\"opens\":\"Opens in 40 min\""},
        {"2027-01-16 21:59:01", "\"opens\":\"Opens now\""},
        {"2027-01-16 22:00:00", "\"opens\":\"Open until 05:00\""},
    };
    for (uint32_t index = 0; index < 5u; index++) {
        CHECK(test, when_seed_single(&spec, "2027-01-16", cases[index].now, true));
        const char *json = when_run(NIGHT_READ, cases[index].now, true);
        CHECK(test, night_kit_json_has(json, "\"when\":\"Saturday 16 January, 22:00 to 05:00\""));
        CHECK(test, night_kit_json_has(json, "\"title\":\"Velvet Saturday\""));
        CHECK(test, night_kit_json_has(json, cases[index].opens));
        CHECK_EQ_U64(test, when_count_text(json, "Velvet Saturday"), 1);
    }
}

static void t_the_clock_change_does_not_change_the_wait(ctest_t *test) {
    night_kit_event_spec spring = {1, "2027-03-28 04:30:00", "2027-03-28 09:00:00", "Spring Set", 1, 0, {0}};
    night_kit_event_spec autumn = {1, "2027-10-31 04:30:00", "2027-10-31 09:00:00", "Autumn Set", 1, 0, {0}};
    CHECK(test, when_seed_single(&spring, "2027-03-27", "2027-03-27 23:00:00", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-03-27 23:00:00", true), "\"opens\":\"Opens in 4 h 30 min\""));
    CHECK(test, when_seed_single(&autumn, "2027-10-30", "2027-10-30 23:00:00", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-10-30 23:00:00", true), "\"opens\":\"Opens in 6 h 30 min\""));
}

static void t_no_event_tonight_leads_with_the_next_one(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 19:20:00", false));
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00", true);
    CHECK(test, night_kit_json_has(json, "\"when\":\"No event tonight. Next: Friday 22 January, 21:30 to 03:00\""));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Paper Lanterns\""));
    CHECK(test, night_kit_json_has(json, "\"to\":\"night:2027-01-22\""));
    CHECK(test, night_kit_json_has(json, "\"opens\":\"In 6 days\""));
    CHECK_EQ_U64(test, when_count_text(json, "Paper Lanterns"), 1);
}

static void t_the_days_until_the_next_event_are_those_of_the_calendar(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-17 21:30:00", "2027-01-18 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 23:59:59", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-01-16 23:59:59", true), "\"opens\":\"Tomorrow\""));
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-17 06:59:59", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-01-17 06:59:59", true), "\"opens\":\"Today\""));
    CHECK(test, !night_kit_json_has(when_run(NIGHT_READ, "2027-01-17 06:59:59", false), "\"opens\":"));
}

static void t_a_next_event_in_another_year_says_the_year(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-02 21:30:00", "2027-01-03 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2026-12-30", "2026-12-30 19:20:00", false));
    const char *json = when_run(NIGHT_READ, "2026-12-30 19:20:00", true);
    CHECK(test, night_kit_json_has(json, "\"when\":\"No event tonight. Next: Saturday 2 January 2027, 21:30 to 03:00\""));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Paper Lanterns\""));
    CHECK_EQ_U64(test, when_count_text(json, "Paper Lanterns"), 1);
}

static void t_the_next_event_stands_once(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 19:20:00", false));
    CHECK_EQ_U64(test, when_count_text(when_run(NIGHT_READ, "2027-01-16 19:20:00", true), "Paper Lanterns"), 1);
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 19:20:00", true));
    CHECK_EQ_U64(test, when_count_text(when_run(NIGHT_READ, "2027-01-16 19:20:00", true), "Paper Lanterns"), 1);
}

static void when_seed_pair(const night_kit_event_spec *today, const night_kit_event_spec *next, const char *now) {
    night_kit_reset();
    memset(&when_copy, 0, sizeof when_copy);
    when_copy.events[0] = *night_kit_add_event(today);
    when_copy.events[1] = *night_kit_add_event(next);
    when_copy.n_events = 2;
    (void)night_kit_collect_cal("2027-01-16", now, &when_cal);
    (void)night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2027-01-16", now, &when_shifts);
    (void)when_collect_running(now);
}

static void t_a_cancelled_night_leads_with_the_next_one(ctest_t *test) {
    night_kit_event_spec cancelled = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 3, 0, {0}};
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    when_seed_pair(&cancelled, &next, "2027-01-16 19:20:00");
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00", true);
    CHECK(test, night_kit_json_has(json, "\"when\":\"Velvet Saturday is cancelled. Next: Friday 22 January, 21:30 to 03:00\""));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Paper Lanterns\""));
    CHECK(test, night_kit_json_has(json, "\"to\":\"night:2027-01-22\""));
    CHECK_EQ_U64(test, when_count_text(json, "is cancelled."), 1);
    CHECK_EQ_U64(test, when_count_text(json, "Paper Lanterns"), 1);
}

static void t_an_event_that_is_over_leads_with_the_next_one(ctest_t *test) {
    night_kit_event_spec over = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 1, 0, {0}};
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    when_seed_pair(&over, &next, "2027-01-17 06:00:00");
    const char *json = when_run(NIGHT_READ, "2027-01-17 06:00:00", true);
    CHECK(test, night_kit_json_has(json, "\"when\":\"The event of tonight is over. Next: Friday 22 January, 21:30 to 03:00\""));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Paper Lanterns\""));
    CHECK_EQ_U64(test, when_count_text(json, "Paper Lanterns"), 1);
}

static void t_a_failed_read_of_the_coming_nights_keeps_the_short_sentence(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 19:20:00", false));
    const char *json = when_run(NIGHT_FAILED, "2027-01-16 19:20:00", true);
    CHECK(test, night_kit_json_has(json, "Whether an earlier event is still running could not be read just now. Load the page again."));
    CHECK(test, night_kit_json_has(json, "Next: Paper Lanterns, Fri 22 Jan."));
    CHECK(test, !night_kit_json_has(json, "\"title\":\"Paper Lanterns\""));
}

static void t_a_failed_calendar_is_said_and_nothing_is_large(ctest_t *test) {
    night_ask ask = {.calendar = NULL, .shifts = NULL, .calendar_state = NIGHT_FAILED,
                     .shifts_state = NIGHT_READ, .running_state = NIGHT_FAILED};
    CHECK(test, night_kit_run_join(&ask, &when_out) && night_kit_check_sound(&when_out));
    const char *json = night_kit_to_json(&when_out);
    CHECK(test, night_kit_json_has(json, "\"text\":\"The events of tonight could not be read just now.\""));
    CHECK(test, !night_kit_json_has(json, "\"title\":"));
}

static void t_a_running_night_of_yesterday_leads_after_seven(ctest_t *test) {
    night_kit_event_spec running = {1, "2027-01-16 22:00:00", "2027-01-17 09:00:00", "Late Velvet", 1, 0, {0}};
    night_kit_event_spec tonight = {2, "2027-01-17 22:00:00", "2027-01-18 05:00:00", "Sunday Echo", 1, 0, {0}};
    night_kit_reset();
    memset(&when_copy, 0, sizeof when_copy);
    when_copy.events[0] = *night_kit_add_event(&running);
    when_copy.events[1] = *night_kit_add_event(&tonight);
    when_copy.n_events = 2;
    CHECK(test, night_kit_collect_cal("2027-01-17", "2027-01-17 08:00:00", &when_cal));
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2027-01-17 08:00:00", &when_shifts));
    CHECK(test, when_collect_running("2027-01-17 08:00:00"));
    const char *json = when_run(NIGHT_READ, "2027-01-17 08:00:00", true);
    CHECK(test, night_kit_json_has(json, "\"when\":\"Since Saturday 16 January, 22:00\""));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Late Velvet\""));
    CHECK(test, night_kit_json_has(json, "\"opens\":\"Open until 09:00. One more event tonight.\""));
}

static void t_two_events_tonight_are_counted(ctest_t *test) {
    night_kit_event_spec first = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 1, 0, {0}};
    night_kit_event_spec second = {2, "2027-01-16 23:00:00", "2027-01-17 06:00:00", "Second Room", 1, 0, {0}};
    when_seed_pair(&first, &second, "2027-01-16 19:20:00");
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00", true);
    CHECK(test, night_kit_json_has(json, "\"opens\":\"Opens in 2 h 40 min. One more event tonight.\""));
}

static void t_a_draft_is_never_the_large_name(ctest_t *test) {
    night_kit_event_spec draft = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Secret Draft", 0, 0, {0}};
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Draft Next", 0, 0, {0}};
    when_seed_pair(&draft, &next, "2027-01-16 19:20:00");
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00", true);
    const char *events_at = strstr(json, "\"events\":[");
    const char *draft_at = strstr(json, "\"title\":\"Secret Draft\"");
    const char *next_at = strstr(json, "\"title\":\"Draft Next\"");
    CHECK(test, events_at != NULL);
    CHECK(test, draft_at == NULL || draft_at > events_at);
    CHECK(test, next_at == NULL || next_at > events_at);
}

static void t_line_up_missing_does_not_stand_on_tonight(ctest_t *test) {
    night_kit_event_spec spec = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 1, 0, {0}};
    CHECK(test, when_seed_single(&spec, "2027-01-16", "2027-01-16 19:20:00", false));
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00", true);
    CHECK(test, !night_kit_json_has(json, "Line-up missing"));
}

static void t_long_non_ascii_title_is_cut_between_letters(ctest_t *test) {
    char name[205];
    size_t offset = 1u;
    name[0] = 'A';
    while (offset + 2u <= 201u) {
        name[offset] = (char)0xD0;
        name[offset + 1u] = (char)0x94;
        offset += 2u;
    }
    name[offset] = '\0';
    night_kit_event_spec spec = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", name, 1, 0, {0}};
    CHECK(test, when_seed_single(&spec, "2027-01-16", "2027-01-16 19:20:00", false));
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00", true);
    CHECK(test, night_kit_json_has(json, "\"title\":\"A") && night_kit_json_has(json, "\xE2\x80\xA6\""));
}

CTEST_SUITE("night_lead_when",
            {"it_opens_in_two_hours_and_forty_minutes", t_it_opens_in_two_hours_and_forty_minutes},
            {"the_clock_change_does_not_change_the_wait", t_the_clock_change_does_not_change_the_wait},
            {"the_days_until_the_next_event_are_those_of_the_calendar", t_the_days_until_the_next_event_are_those_of_the_calendar},
            {"no_event_tonight_leads_with_the_next_one", t_no_event_tonight_leads_with_the_next_one},
            {"a_next_event_in_another_year_says_the_year", t_a_next_event_in_another_year_says_the_year},
            {"the_next_event_stands_once", t_the_next_event_stands_once},
            {"a_cancelled_night_leads_with_the_next_one", t_a_cancelled_night_leads_with_the_next_one},
            {"an_event_that_is_over_leads_with_the_next_one", t_an_event_that_is_over_leads_with_the_next_one},
            {"a_failed_read_of_the_coming_nights_keeps_the_short_sentence", t_a_failed_read_of_the_coming_nights_keeps_the_short_sentence},
            {"a_failed_calendar_is_said_and_nothing_is_large", t_a_failed_calendar_is_said_and_nothing_is_large},
            {"a_running_night_of_yesterday_leads_after_seven", t_a_running_night_of_yesterday_leads_after_seven},
            {"two_events_tonight_are_counted", t_two_events_tonight_are_counted},
            {"a_draft_is_never_the_large_name", t_a_draft_is_never_the_large_name},
            {"line_up_missing_does_not_stand_on_tonight", t_line_up_missing_does_not_stand_on_tonight},
            {"long_non_ascii_title_is_cut_between_letters", t_long_non_ascii_title_is_cut_between_letters})
