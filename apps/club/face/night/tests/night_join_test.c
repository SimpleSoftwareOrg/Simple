#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

static night_kit_buf join_cal;
static night_kit_buf join_shifts;
static night_kit_buf join_out;

static const char golden_simple[] =
    "[{\"id\":\"night\",\"night\":20791,\"day_words\":\"Today, Fri 4 Dec\",\"count\":1,"
    "\"earlier\":\"night:2026-12-03\",\"later\":\"night:2026-12-05\","
    "\"earlier_words\":\"Thu 3 Dec\",\"later_words\":\"Sat 5 Dec\","
    "\"calm\":[],\"troubles\":[],\"before\":[],"
    "\"events\":[{\"id\":\"e1000000-0000-0000-0000-000000000001\","
    "\"to\":\"event:e1000000-0000-0000-0000-000000000001\","
    "\"head\":[{\"title\":\"Velvet\",\"time_words\":\"22:00 to 06:00\"}],"
    "\"facts\":[{\"text\":\"Line-up: DJ Alpha\"},{\"text\":\"Dress: Black\"}],"
    "\"miss\":[],\"about\":[{\"text\":\"Short EN\"}],"
    "\"tickets\":[{\"id\":\"e1000000-0000-0000-0000-000000000001.1\",\"name\":\"Single\","
    "\"price_words\":\"15.00\xC2\xA0\xE2\x82\xAC\"},"
    "{\"id\":\"e1000000-0000-0000-0000-000000000001.2\",\"name\":\"Couple\","
    "\"price_words\":\"25.00\xC2\xA0\xE2\x82\xAC for two\"}],"
    "\"notes\":[],\"state_rows\":[],"
    "\"mine\":[{\"id\":\"e1000000-0000-0000-0000-000000000001.1.1\","
    "\"text\":\"You work: barman, 22:00 to 06:00\"}],\"mine_notes\":[]}],\"ways\":[{\"id\":\"night\",\"to\":\"night:2026-12-04\"}],\"lead\":[],\"sides\":[]}]";

static const char golden_two[] =
    "[{\"id\":\"night\",\"night\":20791,\"day_words\":\"Today, Fri 4 Dec\",\"count\":2,"
    "\"earlier\":\"night:2026-12-03\",\"later\":\"night:2026-12-05\","
    "\"earlier_words\":\"Thu 3 Dec\",\"later_words\":\"Sat 5 Dec\","
    "\"calm\":[],\"troubles\":[],\"before\":[],"
    "\"events\":[{\"id\":\"e1000000-0000-0000-0000-000000000001\","
    "\"to\":\"event:e1000000-0000-0000-0000-000000000001\","
    "\"head\":[{\"title\":\"First\",\"time_words\":\"20:00 to 23:00\"}],"
    "\"facts\":[{\"text\":\"The website's texts for this event have not arrived here.\"}],"
    "\"miss\":[],\"about\":[],\"tickets\":[],\"notes\":[],"
    "\"state_rows\":[],\"mine\":[],\"mine_notes\":[]},"
    "{\"id\":\"e1000000-0000-0000-0000-000000000002\","
    "\"to\":\"event:e1000000-0000-0000-0000-000000000002\","
    "\"head\":[{\"title\":\"Second\",\"time_words\":\"23:00 to 06:00\"}],"
    "\"facts\":[{\"text\":\"The website's texts for this event have not arrived here.\"}],"
    "\"miss\":[],\"about\":[],\"tickets\":[],\"notes\":[],"
    "\"state_rows\":[],"
    "\"mine\":[{\"id\":\"e1000000-0000-0000-0000-000000000002.2.1\","
    "\"text\":\"You work: host, 23:00 to 06:00\"}],\"mine_notes\":[]}],\"ways\":[{\"id\":\"night\",\"to\":\"night:2026-12-04\"}],\"lead\":[],\"sides\":[]}]";

static const char golden_failed[] =
    "[{\"id\":\"night\",\"calm\":[],\"troubles\":[{\"id\":\"trouble-1\","
    "\"text\":\"The events of this night could not be read just now.\"}],\"before\":[],\"events\":[],\"ways\":[],\"lead\":[],\"sides\":[]}]";

static const char join_undated[] = "You have a shift whose event is no longer in the calendar. Its day is not known here.";

static bool join_run(bool one_night) {
    rows_data cal_data;
    rows_data shift_data;
    if (!night_kit_open_cal(&join_cal, &cal_data) || !night_kit_open_shifts(&join_shifts, &shift_data)) return false;
    night_ask ask = {
        .calendar = &cal_data,
        .shifts = &shift_data,
        .calendar_state = NIGHT_READ,
        .shifts_state = NIGHT_READ,
        .one_night = one_night,
    };
    return night_kit_run_join(&ask, &join_out) && night_kit_check_sound(&join_out);
}

static bool join_seed_velvet(void) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Velvet", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    venue_calendar_content_entry *content = NULL;
    night_kit_reset();
    night_kit_add_event(&event);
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

static void t_two_events_with_a_shift_at_the_second_match_golden(ctest_t *test) {
    night_kit_event_spec first = {1, "2026-12-04 20:00:00", "2026-12-04 23:00:00", "First", 1, 0, {0}};
    night_kit_event_spec second = {2, "2026-12-04 23:00:00", "2026-12-05 06:00:00", "Second", 1, 0, {0}};
    night_kit_shift_spec shift = {2, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    night_kit_add_event(&first);
    night_kit_add_event(&second);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    CHECK_EQ_STR(test, night_kit_to_json(&join_out), golden_two);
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
    night_kit_add_event(&event);
    night_kit_add_shift(&first);
    night_kit_add_shift(&second);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "e1000000-0000-0000-0000-000000000001.1.1"));
    CHECK(test, night_kit_json_has(json, "e1000000-0000-0000-0000-000000000001.2.1"));
    CHECK(test, night_kit_json_has(json, "This shift overlaps another one of yours."));
}

static void t_no_shift_leaves_mine_empty(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Alone", 1, 0, {0}};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&event);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"troubles\":[],\"before\":[],\"events\":["));
    CHECK(test, night_kit_json_has(json, "\"mine\":[],\"mine_notes\":[]"));
}

static void t_calm_night_is_handed_on(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Alone", 1, 0, {0}};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&event);
    CHECK(test, night_kit_collect_cal("2026-12-03", "2026-12-03 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-03", "2026-12-03 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "No event on this night. Next: Alone, Tomorrow, Fri 4 Dec."));
    CHECK(test, night_kit_json_has(json, "\"events\":[]"));
}

static void t_over_event_beside_running_shows_work_and_no_trouble(ctest_t *test) {
    night_kit_event_spec done = {1, "2026-12-04 10:00:00", "2026-12-04 12:00:00", "Early", 1, 0, {0}};
    night_kit_event_spec live = {2, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Late", 1, 0, {0}};
    night_kit_shift_spec first = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_shift_spec second = {2, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&done);
    night_kit_add_event(&live);
    night_kit_add_shift(&first);
    night_kit_add_shift(&second);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 18:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 18:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"troubles\":[]"));
    CHECK(test, night_kit_json_has(json, "\"time_words\":\"10:00 to 12:00, over\""));
    CHECK(test, night_kit_json_has(json, "\"text\":\"You work: barman, 10:00 to 12:00\"}]"));
    CHECK(test, night_kit_json_has(json, "\"title\":\"Late\""));
    CHECK(test, night_kit_json_has(json, "\"text\":\"You work: host, 22:00 to 06:00\""));
}

static void t_missing_parent_before_first_read_is_told(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Gone", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    night_kit_drop_cal_event(1);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true) && night_kit_json_has(night_kit_to_json(&join_out), "\"troubles\":[]"));
    CHECK(test, join_run(false) && night_kit_json_has(night_kit_to_json(&join_out), join_undated));
}

static void t_missing_parent_after_both_reads(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Race", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    night_kit_drop_cal_event(1);
    CHECK(test, join_run(true));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out), "\"troubles\":[]"));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out), "You work: barman, 22:00 to 06:00"));
}

static void t_missing_parent_shift_says_gone(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Race", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    night_kit_drop_cal_event(1);
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true) && night_kit_json_has(night_kit_to_json(&join_out), "\"troubles\":[]"));
    CHECK(test, join_run(false) && night_kit_json_has(night_kit_to_json(&join_out), join_undated));
}

static void t_missing_parent_cal_without_event_while_shift_is_planned(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Late", 1, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_reset();
    night_kit_add_event(&event);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    night_kit_drop_cal_event(1);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, join_run(false));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out),
                                   "You have a shift on this night, but its event is no longer in the calendar."));
    CHECK(test, join_run(true));
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out),
                                   "You have a shift on this night, but its event is no longer in the calendar."));
}

static void t_open_shifts_skip_tomorrow_and_keep_running_overnight(ctest_t *test) {
    night_kit_event_spec tonight = {1, "2026-12-04 22:00:00", "2026-12-05 10:00:00", "AllNight", 1, 0, {0}};
    night_kit_event_spec tomorrow = {2, "2026-12-05 22:00:00", "2026-12-06 05:00:00", "Tomorrow", 1, 0, {0}};
    night_kit_shift_spec shift_one = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_shift_spec shift_two = {2, NIGHT_KIT_POS_HOST, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&tonight);
    night_kit_add_event(&tomorrow);
    night_kit_add_shift(&shift_one);
    night_kit_add_shift(&shift_two);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-05 08:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts_open(NIGHT_KIT_PERSON_SAM, "2026-12-05 08:00:00", &join_shifts));
    CHECK(test, join_run(false));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"troubles\":[]"));
    CHECK(test, night_kit_json_has(json, "\"text\":\"You: barman, 22:00 to 10:00.\""));
    CHECK(test, !night_kit_json_has(json, "Tomorrow"));
    CHECK(test, !night_kit_json_has(json, "host"));
}

static void t_cancelled_event_puts_state_and_shift_note(ctest_t *test) {
    night_kit_event_spec cancelled = {1, "2026-12-04 22:00:00", "2026-12-05 04:00:00", "Off", 3, 0, {0}};
    night_kit_shift_spec shift = {1, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&cancelled);
    night_kit_add_shift(&shift);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 12:00:00", &join_shifts));
    CHECK(test, join_run(true));
    json = night_kit_to_json(&join_out);
    CHECK(test, night_kit_json_has(json, "\"state_rows\":[{\"text\":\"Cancelled\"}]"));
    CHECK(test, night_kit_json_has(json, "\"mine_notes\":[{\"text\":\"This event is cancelled.\"}]"));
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
        night_kit_add_event(&spec);
    }
    night_kit_shift_spec ninth = {9, NIGHT_KIT_POS_BARMAN, 1, 0, 0, NIGHT_KIT_PERSON_SAM};
    night_kit_add_shift(&ninth);
    CHECK(test, night_kit_collect_cal("2026-12-04", "2026-12-04 10:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 10:00:00", &join_shifts));
    CHECK(test, join_run(true));
    CHECK(test, rows_data_open(&out_data, join_out.place, join_out.bytes, &night_plan_table));
    CHECK(test, rows_data_next(&out_data, &out_root));
    CHECK_EQ_U64(test, rows_data_rest(&out_data, out_root, 5), 1);
    CHECK(test, night_kit_json_has(night_kit_to_json(&join_out),
                                   "You also work at another event of this night: Event 9"));
}

static const char *join_run_at(const char *now_text, bool one_night) {
    rows_data cal_data;
    rows_data shift_data;
    if (!night_kit_open_cal(&join_cal, &cal_data) || !night_kit_open_shifts(&join_shifts, &shift_data)) return "";
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .calendar_state = NIGHT_READ, .shifts_state = NIGHT_READ,
                     .one_night = one_night, .has_now = true, .now_utc = night_kit_local(now_text)};
    if (!night_kit_run_join(&ask, &join_out) || !night_kit_check_sound(&join_out)) return "";
    return night_kit_to_json(&join_out);
}

static void t_line_up_missing_boundaries(ctest_t *test) {
    static const struct {
        const char *now_text;
        bool missing;
    } cases[] = {
        {"2026-12-04 23:00:00", true},  {"2026-12-04 22:00:00", true},  {"2026-12-04 21:59:00", false},
        {"2026-12-11 12:00:00", true},  {"2026-12-11 23:00:00", true},  {"2026-12-12 12:00:00", false},
    };
    night_kit_event_spec event = {1, "2026-12-11 22:00:00", "2026-12-12 04:00:00", "Winter Set", 1, 0, {0}};
    night_kit_reset();
    night_kit_add_event(&event);
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const char *json = NULL;
        CHECK(test, night_kit_collect_cal("2026-12-11", cases[index].now_text, &join_cal));
        CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-11", cases[index].now_text, &join_shifts));
        json = join_run_at(cases[index].now_text, true);
        CHECK(test, night_kit_json_has(json, "\"miss\":[{\"text\":\"Line-up missing\"}]") == cases[index].missing);
        CHECK(test, !night_kit_json_has(json, "Not") && !night_kit_json_has(json, "yet"));
    }
}

static void t_unknown_facts_are_omitted(ctest_t *test) {
    night_kit_event_spec event = {1, "2026-12-20 22:00:00", "2026-12-21 04:00:00", "Quiet Set", 1, 0, {0}};
    const char *json = NULL;
    night_kit_reset();
    night_kit_add_event(&event);
    CHECK(test, night_kit_collect_cal("2026-12-20", "2026-12-04 12:00:00", &join_cal));
    CHECK(test, night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-20", "2026-12-04 12:00:00", &join_shifts));
    json = join_run_at("2026-12-04 12:00:00", true);
    CHECK(test, night_kit_json_has(json, "\"miss\":[]") && night_kit_json_has(json, "\"about\":[]"));
    CHECK(test, !night_kit_json_has(json, "Not") && !night_kit_json_has(json, "yet"));
    CHECK(test, !night_kit_json_has(json, "Dress:") && !night_kit_json_has(json, "Line-up:"));
}

CTEST_SUITE("night_join",
            {"shift_under_event_golden", t_a_shift_under_its_event_matches_the_simple_golden},
            {"two_events_golden", t_two_events_with_a_shift_at_the_second_match_golden},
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
            {"line_up_missing_boundaries", t_line_up_missing_boundaries},
            {"unknown_facts_are_omitted", t_unknown_facts_are_omitted},
            {"nine_events_rest_and_ninth_shift", t_nine_events_forward_rest_and_report_ninth_shift})
