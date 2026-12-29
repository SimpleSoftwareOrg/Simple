#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

enum { JOIN_MISSING_BYTES = 40 };

static night_kit_buf join_cal;
static night_kit_buf join_shifts;
static night_kit_buf join_out;

static const char golden_simple[] =
    "[{\"id\":\"night\",\"night_day\":\"2026-12-04\",\"events_count\":1,\"left_out_count\":0,\"next_title\":null,\"next_day\":null,"
    "\"next_other_year\":null,\"next_in_days_count\":null,\"to_next\":null,\"earlier_day\":null,\"later_day\":null,"
    "\"to_earlier\":null,\"to_later\":null,\"troubles\":[],\"lead\":[],"
    "\"events\":[{\"id\":\"e1000000-0000-0000-0000-000000000001\",\"title\":\"Velvet\",\"start_at\":\"2026-12-04T22:00\","
    "\"end_at\":\"2026-12-05T06:00\",\"state\":\"open\",\"kind\":\"party\",\"line_up\":\"DJ Alpha\",\"line_up_more_count\":0,"
    "\"about\":\"Short EN\",\"dress\":\"Black\",\"what\":\"coming\",\"first\":true,\"leads\":false,\"night_day\":\"2026-12-04\","
    "\"other_year\":false,\"to_night\":\"night:2026-12-04\",\"series\":null,"
    "\"tickets\":[{\"id\":\"e1000000-0000-0000-0000-000000000001.1\",\"name\":\"Single\",\"number_count\":1,\"for_two\":false,"
    "\"price_cents\":1500},{\"id\":\"e1000000-0000-0000-0000-000000000001.2\",\"name\":\"Couple\",\"number_count\":2,"
    "\"for_two\":true,\"price_cents\":2500}],\"mine\":[{\"id\":\"e1000000-0000-0000-0000-000000000001.1.1\","
    "\"position_name\":\"barman\",\"position_number\":1,\"start_at\":\"2026-12-04T22:00\",\"end_at\":\"2026-12-05T06:00\","
    "\"state\":\"planned\",\"overlap\":false,\"leads\":false,\"overlap_title\":null,\"overlap_start_at\":null,"
    "\"overlap_end_at\":null}]}]}]";

static const char golden_failed[] =
    "[{\"id\":\"night\",\"night_day\":null,\"events_count\":null,\"left_out_count\":null,\"next_title\":null,\"next_day\":null,"
    "\"next_other_year\":null,\"next_in_days_count\":null,\"to_next\":null,\"earlier_day\":null,\"later_day\":null,"
    "\"to_earlier\":null,\"to_later\":null,\"troubles\":[{\"id\":\"trouble-1\",\"why\":\"calendar_unread\",\"title\":null}],"
    "\"lead\":[],\"events\":[]}]";

static const char join_barman[] =
    "\"mine\":[{\"id\":\"e1000000-0000-0000-0000-000000000001.1.1\",\"position_name\":\"barman\",\"position_number\":1,\"start_at\":\"2026-12-04T22:00\"";

static bool join_run(bool one_night) {
    rows_data cal_data;
    rows_data shift_data;
    if (!night_kit_open_cal(&join_cal, &cal_data) || !night_kit_open_shifts(&join_shifts, &shift_data)) return false;
    night_ask ask = {
        .calendar = &cal_data,
        .shifts = &shift_data,
        .calendar_state = NIGHT_READ,
        .shifts_state = NIGHT_READ,
        .now_utc = night_kit_local("2026-12-04 12:00:00"),
        .one_night = one_night,
    };
    return night_kit_run_join(&ask, &join_out) && night_kit_check_sound(&join_out);
}

static bool join_seed_velvet(void) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Velvet", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    venue_calendar_content_entry *content = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&event);
    content = night_kit_add_content(1);
    night_kit_add_ticket(content, "Single", 1500, 0);
    night_kit_add_ticket(content, "Couple", 2500, 1);
    night_kit_set_djs(content, "DJ Alpha");
    night_kit_set_short(content, "Short EN");
    night_kit_set_dress(content, "Black");
    night_kit_add_shift(&shift);
    return night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal) &&
           night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts);
}

static void t_a_shift_under_its_event_matches_the_simple_golden(ctest_t *test) {
    CHECK(test, join_seed_velvet());
    CHECK(test, join_run(true));
    CHECK_EQ_STR(test, night_kit_to_json(&join_out), golden_simple);
}

static void t_two_events_with_a_shift_at_the_second(ctest_t *test) {
    night_kit_event_spec first = {1, "2026-12-04 20:00:00", "2026-12-04 23:00:00", "First", 1, 0, {0}};
    night_kit_event_spec second = {2, "2026-12-04 23:00:00", "2026-12-05 06:00:00", "Second", 1, 0, {0}};
    night_kit_shift_spec shift = {2, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    (void)night_kit_add_event(&first);
    (void)night_kit_add_event(&second);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    const char *json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"title\":\"First\",\"what\":\"coming\",\"night_day\":\"2026-12-04\",\"start_at\":\"2026-12-04T20:00\""));
    CHECK(test, night_kit_json_has(json, "\"first\":true"));
    CHECK(test, night_kit_json_has(json, "\"mine\":[]},{\"id\":\"e1000000-0000-0000-0000-000000000002\",\"title\":\"Second\""));
    CHECK(test, night_kit_json_has(json, "\"start_at\":\"2026-12-04T23:00\",\"end_at\":\"2026-12-05T06:00\",\"state\":\"open\",\"first\":false"));
    CHECK(test, night_kit_json_has(json, "\"position_name\":\"host\",\"position_number\":2,\"start_at\":\"2026-12-04T23:00\""));
    CHECK_EQ_U64(test, night_kit_count(json, "\"position_name\""), 1);
}

static void t_failed_calendar_matches_golden_and_ignores_shifts(ctest_t *test) {
    night_ask ask = {
        .calendar = NULL,
        .shifts = NULL,
        .calendar_state = NIGHT_FAILED,
        .shifts_state = NIGHT_FAILED,
        .one_night = true,
    };
    CHECK(test, night_kit_run_join(&ask, &join_out));
    CHECK(test, night_kit_check_sound(&join_out));
    CHECK_EQ_STR(test, night_kit_to_json(&join_out), golden_failed);
}

static void t_two_shifts_at_one_event_keep_both_and_overlap_note(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Double", 1, 0, {0}};
    night_kit_shift_spec first = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_shift_spec second = {1, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&event);
    night_kit_add_shift(&first);
    night_kit_add_shift(&second);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, join_barman) && night_kit_json_has(json, "\"position_name\":\"host\""));
    CHECK_EQ_U64(test, night_kit_count(json, "\"overlap\":true"), 2);
    CHECK(test, night_kit_json_has(json, "\"position_name\":\"host\",\"overlap\":true,\"overlap_title\":null,\"overlap_start_at\":\"2026-12-04T22:00\","
                                         "\"overlap_end_at\":\"2026-12-05T06:00\""));
}

static void t_no_shift_leaves_mine_empty(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Alone", 1, 0, {0}};
    const char *json = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&event);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"troubles\":[],\"lead\":[],\"events\":[{"));
    CHECK(test, night_kit_json_has(json, "\"mine\":[]"));
}

static void t_calm_night_is_handed_on(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Alone", 1, 0, {0}};
    const char *json = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&event);
    CHECK(test, night_kit_collect_cal("2026-12-03", "2026-12-03 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-03", "2026-12-03 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"events_count\":0,\"left_out_count\":0,\"next_title\":\"Alone\",\"next_day\":\"2026-12-04\","
                                         "\"next_in_days_count\":1"));
    CHECK(test, night_kit_json_has(json, "\"events\":[]"));
}

static void t_over_event_beside_running_shows_work_and_no_trouble(ctest_t *test) {
    night_kit_event_spec done = {1, "2026-12-04 10:00:00", "2026-12-04 12:00:00", "Early", 1, 0, {0}};
    night_kit_event_spec live = {2, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Late", 1, 0, {0}};
    night_kit_shift_spec first = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_shift_spec second = {2, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&done);
    (void)night_kit_add_event(&live);
    night_kit_add_shift(&first);
    night_kit_add_shift(&second);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 18:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 18:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"troubles\":[]"));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Early\",\"what\":\"over\",\"night_day\":\"2026-12-04\",\"start_at\":\"2026-12-04T10:00\""));
    CHECK(test, night_kit_json_has(json, "\"position_name\":\"barman\",\"position_number\":1,\"start_at\":\"2026-12-04T10:00\","
                                         "\"end_at\":\"2026-12-04T12:00\""));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Late\",\"what\":\"coming\""));
    CHECK(test, night_kit_json_has(json, "\"position_name\":\"host\",\"position_number\":2,\"start_at\":\"2026-12-04T22:00\",\"end_at\":\"2026-12-05T06:00\""));
}

static void t_missing_parent_before_first_read_is_told(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Gone", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    (void)night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    night_kit_drop_cal_event(1);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true) && night_kit_json_has(night_kit_to_json(&join_out), "\"troubles\":[]"));
    CHECK(test, join_run(false) && night_kit_troubled(night_kit_to_json(&join_out), "event_gone_undated"));
}

static void t_missing_parent_after_both_reads(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Race", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    (void)night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    night_kit_drop_cal_event(1);
    CHECK(test, join_run(true));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out), "\"troubles\":[]"));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out), join_barman));
}

static void t_missing_parent_shift_says_gone(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Race", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    (void)night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    night_kit_drop_cal_event(1);
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true) && night_kit_json_has(night_kit_to_json(&join_out), "\"troubles\":[]"));
    CHECK(test, join_run(false) && night_kit_troubled(night_kit_to_json(&join_out), "event_gone_undated"));
}

static void t_missing_parent_cal_without_event_while_shift_is_planned(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Late", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    (void)night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    night_kit_drop_cal_event(1);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, join_run(false));
    CHECK(test, night_kit_troubled(night_kit_to_json(&join_out), "event_gone"));
    CHECK(test, join_run(true));
    CHECK(test, night_kit_troubled(night_kit_to_json(&join_out), "event_gone"));
}

static void t_open_shifts_skip_tomorrow_and_keep_running_overnight(ctest_t *test) {
    night_kit_event_spec tonight = {1, "2026-12-04 22:00:00", "2026-12-05 10:00:00", "AllNight", 1, 0, {0}};
    night_kit_event_spec tomorrow = {2, "2026-12-05 22:00:00", "2026-12-06 05:00:00", "Tomorrow", 1, 0, {0}};
    night_kit_shift_spec shift_one = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_shift_spec shift_two = {2, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&tonight);
    (void)night_kit_add_event(&tomorrow);
    night_kit_add_shift(&shift_one);
    night_kit_add_shift(&shift_two);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-05 08:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-05 08:00:00", &join_shifts));
    CHECK(test, join_run(false));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"troubles\":[]"));
    CHECK(test, night_kit_json_has(json, "\"my_state\":\"planned\",\"my_position\":\"barman\",\"my_position_number\":1,\"my_start_at\":\"2026-12-04T22:00\","
                                         "\"my_end_at\":\"2026-12-05T10:00\""));
    CHECK(test, night_kit_count(json, "Tomorrow") == 0 && night_kit_json_has(json, "\"next_title\":null,\"next_day\":null"));
    CHECK(test, !night_kit_json_has(json, "host"));
}

static void t_cancelled_event_puts_state_and_shift_note(ctest_t *test) {
    night_kit_event_spec cancelled = {1, "2026-12-04 22:00:00", "2026-12-05 04:00:00", "Off", 3, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&cancelled);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"state\":\"cancelled\",\"first\":true"));
    CHECK(test, night_kit_json_has(json, "\"state\":\"cancelled\",\"leads\":false"));
}

static void t_nine_events_forward_rest_and_report_ninth_shift(ctest_t *test) {
    char start[32];
    char end[32];
    char name[32];
    rows_data out_data;
    rows_place out_root = {0};
    night_kit_reset();
    for (unsigned number = 1; number <= 9; number++) {
        (void)snprintf(start, sizeof start, "2026-12-04 %02u:00:00", 12 + number);
        (void)snprintf(end, sizeof end, "2026-12-04 %02u:30:00", 12 + number);
        (void)snprintf(name, sizeof name, "Event %u", number);
        night_kit_event_spec spec = {number, start, end, name, 1, 0, {0}};
        (void)night_kit_add_event(&spec);
    }
    night_kit_shift_spec ninth = {9, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_add_shift(&ninth);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 10:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 10:00:00", &join_shifts));
    CHECK(test, join_run(true));
    CHECK(test, rows_data_open(&out_data, join_out.place, join_out.bytes, &night_table));
    CHECK(test, rows_data_next(&out_data, &out_root));
    CHECK_EQ_U64(test, rows_data_rest(&out_data, out_root, 5), 1);
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out), "\"events_count\":9,\"left_out_count\":1"));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out), "\"why\":\"elsewhere\",\"title\":\"Event 9\""));
}

static const char *join_run_at(const char *now_text, bool one_night) {
    rows_data cal_data;
    rows_data shift_data;
    if (!night_kit_open_cal(&join_cal, &cal_data) || !night_kit_open_shifts(&join_shifts, &shift_data)) return "";
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .calendar_state = NIGHT_READ, .shifts_state = NIGHT_READ,
                     .one_night = one_night, .now_utc = night_kit_local(now_text)};
    if (!night_kit_run_join(&ask, &join_out) || !night_kit_check_sound(&join_out)) return "";
    return night_kit_to_json(&join_out);
}

static void t_unknown_facts_are_not_known(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-20 22:00:00", "2026-12-21 04:00:00", "Quiet Set", 1, 0, {0}};
    const char *json = NULL;
    night_kit_reset();
    (void)night_kit_add_event(&event);
    CHECK(test, night_kit_collect_cal("2026-12-20", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-20", "2026-12-04 12:00:00", &join_shifts));
    json = join_run_at("2026-12-04 12:00:00", true);
    CHECK(test, night_kit_json_has(json, "\"line_up\":null,\"line_up_more_count\":null,\"about\":null,\"dress\":null,\"tickets\":[],\"mine\":[]"));
}

static void t_what_a_page_compares_is_always_told(ctest_t *test) {
    static const char *const compared[] = {"what", "state", "first", "leads", "my_state", "begun", "from_before", "other_year",
                                           "overlap", "for_two", "line_up_more_count", "events_count", "left_out_count", "over_count"};
    char missing[JOIN_MISSING_BYTES];
    CHECK(test, join_seed_velvet());
    for (uint32_t index = 0; index < 2u * (sizeof compared / sizeof compared[0]); index++) {
        const char *name = compared[index / 2u];
        CHECK(test, join_run(index % 2u == 1u));
        CHECK(test, snprintf(missing, sizeof missing, "\"%s\":null", name) > 0);
        CHECK_EQ_STR(test, night_kit_json_has(night_kit_to_json(&join_out), missing) ? name : "told", "told");
    }
    CHECK(test, join_run(false));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out), "\"my_state\":\"planned\""));
}

CTEST_SUITE("night_join",
            {"shift_under_event_golden", t_a_shift_under_its_event_matches_the_simple_golden},
            {"two_events_with_a_shift_at_the_second", t_two_events_with_a_shift_at_the_second},
            {"failed_calendar_golden", t_failed_calendar_matches_golden_and_ignores_shifts},
            {"two_shifts_one_event", t_two_shifts_at_one_event_keep_both_and_overlap_note},
            {"no_shift_leaves_mine_empty", t_no_shift_leaves_mine_empty},
            {"calm_night_is_handed_on", t_calm_night_is_handed_on},
            {"over_event_beside_running", t_over_event_beside_running_shows_work_and_no_trouble},
            {"missing_parent_before_first_read", t_missing_parent_before_first_read_is_told},
            {"missing_parent_after_both_reads", t_missing_parent_after_both_reads},
            {"missing_parent_shift_says_gone", t_missing_parent_shift_says_gone},
            {"missing_parent_cal_missing_shift_planned", t_missing_parent_cal_without_event_while_shift_is_planned},
            {"open_shifts_tomorrow_and_overnight", t_open_shifts_skip_tomorrow_and_keep_running_overnight},
            {"cancelled_state_and_shift_note", t_cancelled_event_puts_state_and_shift_note},
            {"unknown_facts_are_not_known", t_unknown_facts_are_not_known},
            {"what_a_page_compares_is_always_told", t_what_a_page_compares_is_always_told},
            {"nine_events_rest_and_ninth_shift", t_nine_events_forward_rest_and_report_ninth_shift})
