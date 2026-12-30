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

static bool when_collect_running(const char *now) {
    calendar_view_upcoming_read read = {.calendar = &when_copy, .scratch = &when_scratch,
                                        .now_utc = night_kit_local(now), .rows = CALENDAR_VIEW_LIMIT_MAX};
    return calendar_view_upcoming_collect(&read, when_running.place, sizeof when_running.place, &when_running.bytes);
}

static const char *when_run(uint8_t running_state, const char *now) {
    rows_data cal_data;
    rows_data shift_data;
    rows_data run_data;
    bool run_open = running_state == NIGHT_READ &&
                    rows_data_open(&run_data, when_running.place, when_running.bytes, &calendar_view_upcoming_table);
    if (!night_kit_open_cal(&when_cal, &cal_data) || !night_kit_open_shifts(&when_shifts, &shift_data)) return "bad";
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .running = run_open ? &run_data : NULL,
                     .now_utc = night_kit_local(now), .calendar_state = NIGHT_READ,
                     .shifts_state = NIGHT_READ, .running_state = running_state};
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
        const char *wait;
    } cases[5] = {
        {"2027-01-16 19:20:00", "\"begun\":false,\"wait_hours_count\":2,\"wait_minutes_count\":40"},
        {"2027-01-16 20:00:00", "\"begun\":false,\"wait_hours_count\":2,\"wait_minutes_count\":0"},
        {"2027-01-16 21:20:00", "\"begun\":false,\"wait_hours_count\":0,\"wait_minutes_count\":40"},
        {"2027-01-16 21:59:01", "\"begun\":false,\"wait_hours_count\":0,\"wait_minutes_count\":0"},
        {"2027-01-16 22:00:00", "\"begun\":true,\"wait_hours_count\":null,\"wait_minutes_count\":null"},
    };
    for (uint32_t index = 0; index < 5u; index++) {
        CHECK(test, when_seed_single(&spec, "2027-01-16", cases[index].now, true));
        const char *json = when_run(NIGHT_READ, cases[index].now);
        CHECK(test, night_kit_json_has(json, "\"what\":\"event\",\"title\":\"Velvet Saturday\",\"night_day\":\"2027-01-16\",\"start_at\":\"2027-01-16T22:00\","
                                             "\"end_at\":\"2027-01-17T05:00\""));
        CHECK(test, night_kit_json_has(json, cases[index].wait));
        CHECK_EQ_U64(test, night_kit_count(json, "\"leads\":true"), 2);
    }
}

static void t_the_clock_change_does_not_change_the_wait(ctest_t *test) {
    night_kit_event_spec spring = {1, "2027-03-28 04:30:00", "2027-03-28 09:00:00", "Spring Set", 1, 0, {0}};
    night_kit_event_spec autumn = {1, "2027-10-31 04:30:00", "2027-10-31 09:00:00", "Autumn Set", 1, 0, {0}};
    CHECK(test, when_seed_single(&spring, "2027-03-27", "2027-03-27 23:00:00", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-03-27 23:00:00"), "\"begun\":false,\"wait_hours_count\":4,\"wait_minutes_count\":30"));
    CHECK(test, when_seed_single(&autumn, "2027-10-30", "2027-10-30 23:00:00", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-10-30 23:00:00"), "\"begun\":false,\"wait_hours_count\":6,\"wait_minutes_count\":30"));
}

static const char when_next[] = "\"what\":\"next\",\"title\":\"Paper Lanterns\",\"night_day\":\"2027-01-22\",\"start_at\":\"2027-01-22T21:30\","
                                "\"end_at\":\"2027-01-23T03:00\",\"to_night\":\"night:2027-01-22\",\"from_before\":false,\"begun\":null";

static void t_no_event_tonight_leads_with_the_next_one(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 19:20:00", false));
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00");
    CHECK(test, night_kit_json_has(json, when_next));
    CHECK(test, night_kit_json_has(json, "\"wait_days_count\":6,\"more_count\":0,\"over_count\":0,\"cancelled_title\":null"));
}

static void t_the_days_until_the_next_event_are_those_of_the_calendar(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-17 21:30:00", "2027-01-18 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 23:59:59", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-01-16 23:59:59"), "\"wait_days_count\":1"));
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-17 06:59:59", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-01-17 06:59:59"), "\"wait_days_count\":0"));
}

static void t_a_next_event_in_another_year_leads_too(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-02 21:30:00", "2027-01-03 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2026-12-30", "2026-12-30 19:20:00", false));
    const char *json = when_run(NIGHT_READ, "2026-12-30 19:20:00");
    CHECK(test, night_kit_json_has(json, "\"what\":\"next\",\"title\":\"Paper Lanterns\",\"night_day\":\"2027-01-02\",\"start_at\":\"2027-01-02T21:30\""));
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
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00");
    CHECK(test, night_kit_json_has(json, when_next));
    CHECK(test, night_kit_json_has(json, "\"cancelled_title\":\"Velvet Saturday\"") && night_kit_json_has(json, "\"cancelled\":[]"));
}

static void t_an_event_that_is_over_leads_with_the_next_one(ctest_t *test) {
    night_kit_event_spec over = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 1, 0, {0}};
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    when_seed_pair(&over, &next, "2027-01-17 06:00:00");
    const char *json = when_run(NIGHT_READ, "2027-01-17 06:00:00");
    CHECK(test, night_kit_json_has(json, when_next) && night_kit_json_has(json, "\"over_count\":1,\"cancelled_title\":null"));
}

static void t_a_failed_read_of_the_coming_nights_leaves_the_next_one_small(ctest_t *test) {
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Paper Lanterns", 1, 0, {0}};
    CHECK(test, when_seed_single(&next, "2027-01-16", "2027-01-16 19:20:00", false));
    const char *json = when_run(NIGHT_FAILED, "2027-01-16 19:20:00");
    CHECK(test, night_kit_troubled(json, "running_unread"));
    CHECK(test, night_kit_json_has(json, "\"next_title\":\"Paper Lanterns\",\"next_day\":\"2027-01-22\",\"next_in_days_count\":6"));
    CHECK(test, night_kit_json_has(json, "\"what\":\"none\",\"title\":null"));
}

static void t_a_failed_calendar_is_said_and_nothing_is_large(ctest_t *test) {
    night_ask ask = {.calendar = NULL, .shifts = NULL, .calendar_state = NIGHT_FAILED,
                     .shifts_state = NIGHT_READ, .running_state = NIGHT_FAILED};
    CHECK(test, night_kit_run_join(&ask, &when_out) && night_kit_check_sound(&when_out));
    const char *json = night_kit_to_json(&when_out);
    CHECK(test, night_kit_json_has(json, "\"id\":\"night\",\"night_day\":null") && night_kit_json_has(json, "\"what\":\"unread\",\"title\":null"));
    CHECK(test, night_kit_json_has(json, "\"troubles\":[{\"id\":\"trouble-1\",\"why\":\"calendar_unread\",\"title\":null}]"));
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
    const char *json = when_run(NIGHT_READ, "2027-01-17 08:00:00");
    CHECK(test, night_kit_json_has(json, "\"what\":\"event\",\"title\":\"Late Velvet\",\"night_day\":\"2027-01-16\",\"start_at\":\"2027-01-16T22:00\","
                                         "\"end_at\":\"2027-01-17T09:00\",\"to_night\":\"night:2027-01-16\",\"from_before\":true,\"begun\":true"));
    CHECK(test, night_kit_json_has(json, "\"more_count\":1"));
}

static void t_two_events_tonight_are_counted(ctest_t *test) {
    night_kit_event_spec first = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 1, 0, {0}};
    night_kit_event_spec second = {2, "2027-01-16 23:00:00", "2027-01-17 06:00:00", "Second Room", 1, 0, {0}};
    when_seed_pair(&first, &second, "2027-01-16 19:20:00");
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00");
    CHECK(test, night_kit_json_has(json, "\"wait_hours_count\":2,\"wait_minutes_count\":40,\"wait_days_count\":null,\"more_count\":1"));
}

static void t_a_draft_is_never_the_large_name(ctest_t *test) {
    night_kit_event_spec draft = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Secret Draft", 0, 0, {0}};
    night_kit_event_spec next = {2, "2027-01-22 21:30:00", "2027-01-23 03:00:00", "Draft Next", 0, 0, {0}};
    when_seed_pair(&draft, &next, "2027-01-16 19:20:00");
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00");
    const char *events_at = strstr(json, "\"events\":[");
    const char *draft_at = strstr(json, "\"title\":\"Secret Draft\"");
    const char *next_at = strstr(json, "\"title\":\"Draft Next\"");
    CHECK(test, events_at != NULL);
    CHECK(test, draft_at == NULL || draft_at > events_at);
    CHECK(test, next_at == NULL || next_at > events_at);
}

static void t_an_unknown_line_up_is_not_known(ctest_t *test) {
    night_kit_event_spec spec = {1, "2027-01-16 22:00:00", "2027-01-17 05:00:00", "Velvet Saturday", 1, 0, {0}};
    CHECK(test, when_seed_single(&spec, "2027-01-16", "2027-01-16 19:20:00", false));
    CHECK(test, night_kit_json_has(when_run(NIGHT_READ, "2027-01-16 19:20:00"), "\"line_up\":null,\"line_up_more_count\":null,\"about\":null,\"dress\":null"));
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
    const char *json = when_run(NIGHT_READ, "2027-01-16 19:20:00");
    CHECK(test, night_kit_json_has(json, "\"title\":\"A") && night_kit_json_has(json, "\xE2\x80\xA6\""));
}

CTEST_SUITE("night_lead_when",
            {"it_opens_in_two_hours_and_forty_minutes", t_it_opens_in_two_hours_and_forty_minutes},
            {"the_clock_change_does_not_change_the_wait", t_the_clock_change_does_not_change_the_wait},
            {"the_days_until_the_next_event_are_those_of_the_calendar", t_the_days_until_the_next_event_are_those_of_the_calendar},
            {"no_event_tonight_leads_with_the_next_one", t_no_event_tonight_leads_with_the_next_one},
            {"a_next_event_in_another_year_leads_too", t_a_next_event_in_another_year_leads_too},
            {"a_cancelled_night_leads_with_the_next_one", t_a_cancelled_night_leads_with_the_next_one},
            {"an_event_that_is_over_leads_with_the_next_one", t_an_event_that_is_over_leads_with_the_next_one},
            {"a_failed_read_of_the_coming_nights_leaves_the_next_one_small", t_a_failed_read_of_the_coming_nights_leaves_the_next_one_small},
            {"a_failed_calendar_is_said_and_nothing_is_large", t_a_failed_calendar_is_said_and_nothing_is_large},
            {"a_running_night_of_yesterday_leads_after_seven", t_a_running_night_of_yesterday_leads_after_seven},
            {"two_events_tonight_are_counted", t_two_events_tonight_are_counted},
            {"a_draft_is_never_the_large_name", t_a_draft_is_never_the_large_name},
            {"an_unknown_line_up_is_not_known", t_an_unknown_line_up_is_not_known},
            {"long_non_ascii_title_is_cut_between_letters", t_long_non_ascii_title_is_cut_between_letters})
