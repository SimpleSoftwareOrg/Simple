#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

static night_kit_buf lead_cal;
static night_kit_buf lead_shifts;
static night_kit_buf lead_running;
static night_kit_buf lead_out;
static venue_calendar_calendar lead_copy;
static calendar_view_scratch lead_scratch;

static uint32_t lead_count_text(const char *haystack, const char *needle) {
    uint32_t count = 0;
    size_t len = strlen(needle);
    const char *cursor = haystack;
    while (len > 0 && (cursor = strstr(cursor, needle)) != NULL) {
        count += 1u;
        cursor += 1;
    }
    return count;
}

static const char *lead_run_ask(uint8_t shift_state, uint8_t running_state, bool one_night) {
    rows_data cal_data;
    rows_data shift_data;
    rows_data run_data;
    bool run_open = rows_data_open(&run_data, lead_running.place, lead_running.bytes, &calendar_view_upcoming_table);
    if (!night_kit_open_cal(&lead_cal, &cal_data) || !night_kit_open_shifts(&lead_shifts, &shift_data)) return "bad";
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .running = run_open ? &run_data : NULL,
                     .calendar_state = NIGHT_READ, .shifts_state = shift_state, .running_state = running_state,
                     .one_night = one_night};
    if (!night_kit_run_join(&ask, &lead_out) || !night_kit_check_sound(&lead_out)) return "bad";
    return night_kit_to_json(&lead_out);
}

static bool lead_seed_one(const char *name, uint8_t status, bool with_shift, const char *now) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 05:00:00", name, status, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    venue_calendar_content_entry *content = NULL;
    night_kit_reset();
    night_kit_add_event(&event);
    content = night_kit_add_content(1);
    night_kit_add_ticket(content, "Door", 1200, 0);
    night_kit_set_djs(content, "DJ Pine");
    if (with_shift) night_kit_add_shift(&shift);
    lead_running.bytes = 0;
    return night_kit_collect_cal("2026-12-04", now, &lead_cal) &&
           night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", now, &lead_shifts);
}

static void t_before_puts_lead_and_omits_duplicates_only(ctest_t *test) {
    const char *json = NULL;
    CHECK(test, lead_seed_one("Cobalt Hall", 3, true, "2026-12-04 12:00:00"));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json,
                                   "\"lead\":[{\"id\":\"lead\",\"title\":\"Cobalt Hall\","
                                   "\"open_rows\":[{\"id\":\"open\",\"text\":\"Tonight, 22:00 to 05:00.\","
                                   "\"to\":\"night:2026-12-04\"}],"
                                   "\"lines\":[{\"text\":\"You: barman, 22:00 to 05:00.\"}]}]"));
    CHECK_EQ_U64(test, lead_count_text(json, "Cobalt Hall"), 1);
    CHECK_EQ_U64(test, lead_count_text(json, "22:00 to 05:00"), 2);
    CHECK(test, night_kit_json_has(json, "DJ Pine") && night_kit_json_has(json, "Door"));
    CHECK(test, night_kit_json_has(json, "Cancelled") && night_kit_json_has(json, "This event is cancelled."));
    CHECK(test, night_kit_json_has(json, "\"mine\":[]"));
}

static void t_two_events_each_name_once_and_shift_at_second(ctest_t *test) {
    night_kit_event_spec first = {1, "2026-12-04 20:00:00", "2026-12-04 23:00:00", "Amber Room", 1, 0, {0}};
    night_kit_event_spec second = {2, "2026-12-04 23:00:00", "2026-12-05 05:00:00", "Moss Club", 1, 0, {0}};
    night_kit_shift_spec shift = {2, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&first);
    night_kit_add_event(&second);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &lead_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &lead_shifts));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK_EQ_U64(test, lead_count_text(json, "Amber Room"), 1);
    CHECK_EQ_U64(test, lead_count_text(json, "Moss Club"), 1);
    CHECK(test, night_kit_json_has(json, "You do not work tonight."));
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &lead_shifts));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK_EQ_U64(test, lead_count_text(json, "Amber Room"), 1);
    CHECK(test, night_kit_json_has(json, "\"text\":\"You: host, 23:00 to 05:00, at Moss Club.\""));
    CHECK(test, night_kit_json_has(json, "\"mine\":[]"));
}

static void t_over_event_uses_before_shift_and_not_over(ctest_t *test) {
    const char *json = NULL;
    CHECK(test, lead_seed_one("Pine Set", 1, true, "2026-12-05 06:00:00"));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "\"text\":\"The event of tonight is over.\""));
    CHECK(test, night_kit_json_has(json, "\"text\":\"You: barman, 22:00 to 05:00, at Pine Set.\""));
    CHECK(test, !night_kit_json_has(json, "Your shift is over."));
    CHECK(test, night_kit_json_has(json, "\"before_mine\":[]"));
}

static void t_empty_night_omits_same_calm_and_keeps_next(ctest_t *test) {
    night_kit_event_spec later = {2, "2026-12-05 22:00:00", "2026-12-06 04:00:00", "Cedar Night", 1, 0, {0}};
    const char *json = NULL;
    night_kit_reset();
    lead_running.bytes = 0;
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &lead_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &lead_shifts));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "\"text\":\"No event tonight.\""));
    CHECK(test, night_kit_json_has(json, "\"calm\":[]"));
    CHECK(test, night_kit_json_has(json, "\"open_rows\":[]"));
    night_kit_add_event(&later);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &lead_cal));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "Next: Cedar Night, Tomorrow, Sat 5 Dec."));
}

static void t_calendar_failed_and_shift_unknown_never_say_no_work(ctest_t *test) {
    night_ask fail_cal = {.calendar = NULL, .shifts = NULL, .calendar_state = NIGHT_FAILED, .shifts_state = NIGHT_READ};
    const char *json = NULL;
    CHECK(test, night_kit_run_join(&fail_cal, &lead_out) && night_kit_check_sound(&lead_out));
    json = night_kit_to_json(&lead_out);
    CHECK(test, night_kit_json_has(json, "\"text\":\"The events of tonight could not be read just now.\""));
    CHECK(test, !night_kit_json_has(json, "You do not work"));
    CHECK(test, lead_seed_one("River Room", 1, false, "2026-12-04 12:00:00"));
    json = lead_run_ask(NIGHT_FAILED, NIGHT_NOT_ASKED, false);
    CHECK(test, !night_kit_json_has(json, "You do not work") && night_kit_json_has(json, "\"lines\":[]"));
    json = lead_run_ask(NIGHT_NOT_FOR_YOU, NIGHT_NOT_ASKED, false);
    CHECK(test, !night_kit_json_has(json, "You do not work") && night_kit_json_has(json, "\"lines\":[]"));
}

static void lead_fill_rest_shifts(rows *builder, const void *subject) {
    (void)subject;
    rows_rest(builder, VIEW_SHIFTS_SHAPE_MINE, 1);
}

static void lead_fill_41_shifts(rows *builder, const void *subject) {
    char row_id[16];
    (void)subject;
    for (uint32_t index = 0; index < 41; index++) {
        (void)snprintf(row_id, sizeof row_id, "other-%u", index);
        rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
        rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr(row_id));
        rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("other-ev"));
        rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT, 20799);
    }
}

static void t_cut_off_shifts_never_say_no_work(ctest_t *test) {
    rows_reply rest_reply = {.fill = lead_fill_rest_shifts};
    rows_reply many_reply = {.fill = lead_fill_41_shifts};
    const char *json = NULL;
    CHECK(test, lead_seed_one("Birch Room", 1, false, "2026-12-04 12:00:00"));
    CHECK(test, rows_collect(&rest_reply, lead_shifts.place, sizeof lead_shifts.place, &lead_shifts.bytes));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, !night_kit_json_has(json, "You do not work") && night_kit_json_has(json, "\"lines\":[]"));
    CHECK(test, rows_collect(&many_reply, lead_shifts.place, sizeof lead_shifts.place, &lead_shifts.bytes));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, !night_kit_json_has(json, "You do not work") && night_kit_json_has(json, "\"lines\":[]"));
}

static void t_gone_shift_never_says_no_work(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 05:00:00", "Slate Hall", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    night_kit_drop_cal_event(1);
    lead_running.bytes = 0;
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &lead_cal));
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-04 12:00:00", &lead_shifts));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "\"text\":\"No event tonight.\""));
    CHECK(test, night_kit_json_has(json, "no longer in the calendar"));
    CHECK(test, !night_kit_json_has(json, "You do not work") && !night_kit_json_has(json, "\"second\":"));
}

static void lead_fill_bad_utf8_cal(rows *builder, const void *subject) {
    static const char bad[] = "Bad\xFFName";
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, 20791);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ev-1"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, (core_str_t){bad, sizeof bad - 1});
    rows_text_data(builder, CALENDAR_VIEW_KEY_SPAN, core_str_from_cstr("22:00 to 04:00"));
}

static void t_refusal_omits_lead_and_keeps_rest(ctest_t *test) {
    rows_reply bad_reply = {.fill = lead_fill_bad_utf8_cal};
    const char *json = NULL;
    CHECK(test, rows_collect(&bad_reply, lead_cal.place, sizeof lead_cal.place, &lead_cal.bytes));
    lead_shifts.bytes = 0;
    lead_running.bytes = 0;
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "\"lead\":[]"));
    CHECK(test, night_kit_json_has(json, "\"time_words\":\"22:00 to 04:00\""));
}

static void t_line_breaks_and_bidi_override_are_cleaned(ctest_t *test) {
    const char *json = NULL;
    CHECK(test, lead_seed_one("North\nHall\xE2\x80\xAE" "Club", 1, false, "2026-12-04 12:00:00"));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "\"title\":\"North Hall Club\""));
    CHECK(test, !night_kit_json_has(json, "\xE2\x80\xAE"));
}

static void t_running_shift_when_running_failed_never_says_no_work(ctest_t *test) {
    night_kit_event_spec early = {1, "2026-12-04 22:00:00", "2026-12-05 09:30:00", "Drift", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    memset(&lead_copy, 0, sizeof lead_copy);
    lead_copy.events[0] = *night_kit_add_event(&early);
    lead_copy.n_events = 1;
    night_kit_add_shift(&shift);
    calendar_view_upcoming_read read = {.calendar = &lead_copy, .scratch = &lead_scratch,
                                        .now_utc = night_kit_local("2026-12-05 08:00:00"),
                                        .rows = CALENDAR_VIEW_LIMIT_MAX};
    CHECK(test, night_kit_collect_cal("2026-12-05", "2026-12-05 08:00:00", &lead_cal));
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-05 08:00:00", &lead_shifts));
    CHECK(test, calendar_view_upcoming_collect(&read, lead_running.place, sizeof lead_running.place, &lead_running.bytes));
    json = lead_run_ask(NIGHT_READ, NIGHT_FAILED, false);
    CHECK(test, !night_kit_json_has(json, "You do not work") && !night_kit_json_has(json, "\"second\":"));
}

static void lead_fill_rest_cal(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, 20791);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ev-1"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr("Harbor Hall"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_SPAN, core_str_from_cstr("22:00 to 04:00"));
    rows_rest(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT, 2);
}

static void t_more_counts_events_that_did_not_fit(ctest_t *test) {
    rows_reply rest_reply = {.fill = lead_fill_rest_cal};
    const char *json = NULL;
    night_kit_reset();
    lead_running.bytes = 0;
    for (uint32_t number = 1; number <= 9; number++) {
        char name[16];
        (void)snprintf(name, sizeof name, "Stage %u", number);
        night_kit_event_spec event = {number, "2026-12-04 22:00:00", "2026-12-05 05:00:00", name, 1, 0, {0}};
        night_kit_add_event(&event);
    }
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &lead_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &lead_shifts));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "\"text\":\"Tonight, 22:00 to 05:00. 8 more events tonight.\""));
    CHECK(test, rows_collect(&rest_reply, lead_cal.place, sizeof lead_cal.place, &lead_cal.bytes));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, false);
    CHECK(test, night_kit_json_has(json, "\"text\":\"Tonight, 22:00 to 04:00. 2 more events tonight.\""));
}

static void t_one_night_never_emits_lead(ctest_t *test) {
    const char *json = NULL;
    CHECK(test, lead_seed_one("Linden Room", 1, true, "2026-12-04 12:00:00"));
    json = lead_run_ask(NIGHT_READ, NIGHT_NOT_ASKED, true);
    CHECK(test, night_kit_json_has(json, "\"lead\":[]"));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Linden Room\""));
    CHECK(test, night_kit_json_has(json, "You work: barman, 22:00 to 05:00"));
}

CTEST_SUITE("night_lead",
            {"before_lead_and_no_duplicates", t_before_puts_lead_and_omits_duplicates_only},
            {"two_events_and_shift_at_second", t_two_events_each_name_once_and_shift_at_second},
            {"over_event_before_shift", t_over_event_uses_before_shift_and_not_over},
            {"empty_night_calm_and_next", t_empty_night_omits_same_calm_and_keeps_next},
            {"calendar_failed_and_shift_unknown", t_calendar_failed_and_shift_unknown_never_say_no_work},
            {"cut_off_shifts_no_work_absent", t_cut_off_shifts_never_say_no_work},
            {"gone_shift_no_work_absent", t_gone_shift_never_says_no_work},
            {"refusal_omits_lead_keeps_rest", t_refusal_omits_lead_and_keeps_rest},
            {"line_breaks_and_bidi_cleaned", t_line_breaks_and_bidi_override_are_cleaned},
            {"running_failed_with_shift_no_work_absent", t_running_shift_when_running_failed_never_says_no_work},
            {"more_counts_events_that_did_not_fit", t_more_counts_events_that_did_not_fit},
            {"one_night_never_emits_lead", t_one_night_never_emits_lead})
