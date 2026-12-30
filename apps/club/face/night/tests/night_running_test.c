#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

static night_kit_buf running_cal;
static night_kit_buf running_shifts;
static night_kit_buf running_rows;
static night_kit_buf running_out;
static venue_calendar_calendar running_copy;
static calendar_view_scratch running_scratch;

static const char running_now[] = "2026-12-05 08:00:00";
static const char running_lead[] =
    "\"id\":\"lead\",\"what\":\"event\",\"title\":\"Velvet\",\"night_day\":\"2026-12-04\",\"start_at\":\"2026-12-04T22:00\","
    "\"end_at\":\"2026-12-05T09:05\",\"to_night\":\"night:2026-12-04\",\"from_before\":true,\"begun\":true,\"wait_hours_count\":null,"
    "\"wait_minutes_count\":null,\"wait_days_count\":null,\"more_count\":1,\"over_count\":0,\"cancelled_title\":null";
static const char running_mine[] = "\"my_state\":\"running\",\"my_position\":\"barman\",\"my_position_number\":1";
static const char running_event[] = "\"what\":\"running\"";

typedef struct running_case {
    uint8_t state;
    bool one_night;
} running_case;

static bool running_seed(uint8_t status, const char *end) {
    night_kit_event_spec velvet = {1, "2026-12-04 22:00:00", end, "Velvet", status, 0, {0}};
    night_kit_event_spec lounge = {2, "2026-12-05 21:00:00", "2026-12-06 04:00:00", "Lounge", 1, 0, {0}};
    night_kit_shift_spec own = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_shift_spec other = {1, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM + 1};
    night_kit_reset();
    memset(&running_copy, 0, sizeof running_copy);
    running_copy.events[0] = *night_kit_add_event(&velvet);
    running_copy.events[1] = *night_kit_add_event(&lounge);
    running_copy.n_events = 2;
    night_kit_add_shift(&own);
    night_kit_add_shift(&other);
    return night_kit_collect_cal("2026-12-05", running_now, &running_cal);
}

static bool running_collect(void) {
    calendar_view_upcoming_read read = {.calendar = &running_copy, .scratch = &running_scratch, .now_utc = night_kit_local(running_now),
                                        .rows = CALENDAR_VIEW_LIMIT_MAX};
    if (!night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, running_now, &running_shifts)) return false;
    return calendar_view_upcoming_collect(&read, running_rows.place, sizeof running_rows.place, &running_rows.bytes);
}

static const char *running_said(running_case one) {
    rows_data calendar;
    rows_data shifts;
    rows_data running;
    if (!running_collect() || !night_kit_open_cal(&running_cal, &calendar) || !night_kit_open_shifts(&running_shifts, &shifts)) return "not collected";
    if (!rows_data_open(&running, running_rows.place, running_rows.bytes, &calendar_view_upcoming_table)) return "not open";
    night_ask ask = {.calendar = &calendar, .shifts = &shifts, .running = one.state == NIGHT_READ ? &running : NULL, .calendar_state = NIGHT_READ,
                     .shifts_state = NIGHT_READ, .running_state = one.state, .one_night = one.one_night, .now_utc = night_kit_local(running_now)};
    if (!night_kit_run_join(&ask, &running_out) || !night_kit_check_sound(&running_out)) return "not joined";
    return night_kit_to_json(&running_out);
}

static void t_a_running_party_leads_while_tonight_s_is_cancelled(ctest_t *test) {
    night_kit_event_spec gone = {2, "2026-12-05 21:00:00", "2026-12-06 04:00:00", "Lounge", 3, 0, {0}};
    CHECK(test, running_seed(1, "2026-12-05 09:05:00"));
    running_copy.events[1].core.status = gone.status;
    night_kit_reset();
    night_kit_event_spec velvet = {1, "2026-12-04 22:00:00", "2026-12-05 09:05:00", "Velvet", 1, 0, {0}};
    (void)night_kit_add_event(&velvet);
    (void)night_kit_add_event(&gone);
    CHECK(test, night_kit_collect_cal("2026-12-05", running_now, &running_cal));
    const char *said = running_said((running_case){.state = NIGHT_READ});
    CHECK(test, night_kit_json_has(said, "\"what\":\"event\",\"title\":\"Velvet\"") && night_kit_json_has(said, "\"end_at\":\"2026-12-05T09:05\""));
    CHECK(test, night_kit_json_has(said, "\"more_count\":0,\"over_count\":0,\"cancelled_title\":null") && night_kit_json_has(said, "\"cancelled\":[]"));
}

static void t_a_party_of_the_night_before_has_its_own_part(ctest_t *test) {
    CHECK(test, running_seed(1, "2026-12-05 09:05:00"));
    const char *said = running_said((running_case){.state = NIGHT_READ});
    CHECK(test, night_kit_json_has(said, running_lead) && night_kit_json_has(said, running_mine));
    CHECK(test, night_kit_json_has(said, "\"id\":\"e1000000-0000-0000-0000-000000000001\",\"title\":\"Velvet\",\"what\":\"running\","
                                         "\"night_day\":\"2026-12-04\""));
    CHECK(test, night_kit_json_has(said, "\"first\":true,\"leads\":true,\"to_night\":\"night:2026-12-04\""));
    CHECK(test, night_kit_json_has(said, "\"title\":\"Lounge\",\"what\":\"coming\""));
    CHECK(test, night_kit_json_has(said, "\"first\":false,\"leads\":false,\"to_night\":\"night:2026-12-05\""));
    CHECK(test, !night_kit_json_has(said, "host"));
}

static void t_a_party_of_the_shown_night_is_no_party_of_before(ctest_t *test) {
    CHECK(test, running_seed(1, "2026-12-05 09:05:00") && night_kit_collect_cal("2026-12-04", running_now, &running_cal));
    CHECK(test, !night_kit_json_has(running_said((running_case){.state = NIGHT_READ}), running_event));
}

static void t_only_an_event_that_takes_place_is_told_as_running(ctest_t *test) {
    static const uint8_t others[] = {0, 2, 3, 4};
    for (size_t index = 0; index < sizeof others; index++) {
        CHECK(test, running_seed(others[index], "2026-12-05 09:05:00"));
        CHECK(test, !night_kit_json_has(running_said((running_case){.state = NIGHT_READ}), running_event));
    }
}

static void t_a_party_removed_or_ended_is_not_told(ctest_t *test) {
    CHECK(test, running_seed(1, "2026-12-05 09:05:00"));
    running_copy.events[0].used = 0;
    CHECK(test, !night_kit_json_has(running_said((running_case){.state = NIGHT_READ}), "Velvet"));
    CHECK(test, running_seed(1, "2026-12-05 07:59:00"));
    CHECK(test, !night_kit_json_has(running_said((running_case){.state = NIGHT_READ}), running_event));
}

static void t_a_shift_removed_leaves_the_party_alone(ctest_t *test) {
    CHECK(test, running_seed(1, "2026-12-05 09:05:00"));
    night_kit_drop_cal_event(1);
    const char *said = running_said((running_case){.state = NIGHT_READ});
    CHECK(test, night_kit_json_has(said, running_lead) && night_kit_json_has(said, "\"my_state\":\"unknown\",\"my_position\":null"));
    CHECK(test, night_kit_json_has(said, "\"tickets\":[],\"mine\":[]"));
}

static void t_two_shifts_at_the_running_party_are_both_told(ctest_t *test) {
    night_kit_shift_spec second = {1, NIGHT_KIT_POS_HOST, 2, 0, 0, NIGHT_KIT_PERSON_SAM};
    CHECK(test, running_seed(1, "2026-12-05 09:05:00"));
    night_kit_add_shift(&second);
    const char *said = running_said((running_case){.state = NIGHT_READ});
    CHECK(test, night_kit_json_has(said, running_mine));
    CHECK(test, night_kit_json_has(said, "\"position_name\":\"barman\"") && night_kit_json_has(said, "\"position_name\":\"host\""));
    CHECK_EQ_U64(test, night_kit_count(said, "\"leads\":true"), 2);
}

static void t_not_read_is_a_trouble_and_not_asked_is_nothing(ctest_t *test) {
    CHECK(test, running_seed(1, "2026-12-05 09:05:00"));
    CHECK(test, night_kit_troubled(running_said((running_case){.state = NIGHT_FAILED}), "running_unread"));
    CHECK(test, night_kit_troubled(running_said((running_case){.state = NIGHT_READ + 40}), "running_unread"));
    const char *said = running_said((running_case){.state = NIGHT_NOT_ASKED, .one_night = true});
    CHECK(test, !night_kit_json_has(said, running_event) && night_kit_json_has(said, "\"troubles\":[]"));
}

CTEST_SUITE("night_running",
            {"a_running_party_leads_while_tonight_s_is_cancelled", t_a_running_party_leads_while_tonight_s_is_cancelled},
            {"a_party_of_the_night_before_has_its_own_part", t_a_party_of_the_night_before_has_its_own_part},
            {"a_party_of_the_shown_night_is_no_party_of_before", t_a_party_of_the_shown_night_is_no_party_of_before},
            {"only_an_event_that_takes_place_is_told_as_running", t_only_an_event_that_takes_place_is_told_as_running},
            {"a_party_removed_or_ended_is_not_told", t_a_party_removed_or_ended_is_not_told},
            {"a_shift_removed_leaves_the_party_alone", t_a_shift_removed_leaves_the_party_alone},
            {"two_shifts_at_the_running_party_are_both_told", t_two_shifts_at_the_running_party_are_both_told},
            {"not_read_is_a_trouble_and_not_asked_is_nothing", t_not_read_is_a_trouble_and_not_asked_is_nothing})
