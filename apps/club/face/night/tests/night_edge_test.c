#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

static night_kit_buf edge_cal;
static night_kit_buf edge_shifts;
static night_kit_buf edge_out;
static unsigned char edge_guard[NIGHT_KIT_PLACE_BYTES + 1];
static char edge_djs[241];
static char edge_body[281];
static char edge_dress[161];

typedef struct edge_event_spec {
    const char *row_id;
    const char *title;
    const char *span;
    uint64_t over;
} edge_event_spec;

typedef struct edge_shift_spec {
    const char *row_id;
    const char *event_id;
    const char *title;
    uint64_t night_day;
} edge_shift_spec;

static bool edge_collect(rows_fill_fn fill, const void *subject, night_kit_buf *out) {
    rows_reply reply = {.fill = fill, .subject = subject};
    return rows_collect(&reply, out->place, sizeof out->place, &out->bytes);
}

static bool edge_join(uint8_t cal_state, uint8_t shift_state, bool one_night) {
    rows_data cal_data;
    rows_data shift_data;
    if (!night_kit_open_cal(&edge_cal, &cal_data) || !night_kit_open_shifts(&edge_shifts, &shift_data)) return false;
    night_ask ask = {
        .calendar = &cal_data,
        .shifts = &shift_data,
        .calendar_state = cal_state,
        .shifts_state = shift_state,
        .one_night = one_night,
    };
    return night_kit_run_join(&ask, &edge_out) && night_kit_check_sound(&edge_out);
}

static void edge_put_cal_event(rows *builder, const edge_event_spec *spec) {
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(spec->row_id));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(spec->title));
    rows_text_data(builder, CALENDAR_VIEW_KEY_SPAN, core_str_from_cstr(spec->span));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, spec->over);
}

static void edge_put_shift(rows *builder, const edge_shift_spec *spec) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr(spec->row_id));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr(spec->event_id));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TITLE, core_str_from_cstr(spec->title));
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT, spec->night_day);
    rows_text_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, core_str_from_cstr("You work: barman"));
}

static void edge_fill_simple_cal(rows *builder, const void *subject) {
    edge_event_spec spec = {"ev-1", "Show", "22:00 to 04:00", 0};
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, 20791);
    edge_put_cal_event(builder, &spec);
}

static void edge_fill_empty(rows *builder, const void *subject) {
    (void)builder;
    (void)subject;
}

static bool edge_state_says(uint8_t cal_state, uint8_t shift_state, const char *wanted) {
    return edge_join(cal_state, shift_state, true) && night_kit_json_has(night_kit_to_json(&edge_out), wanted);
}

static void t_null_args_return_false(ctest_t *test) {
    uint32_t bytes = 99;
    rows_data cal_data;
    CHECK(test, edge_collect(edge_fill_simple_cal, NULL, &edge_cal));
    CHECK(test, !night_join(NULL, edge_out.place, sizeof edge_out.place, &bytes) && bytes == 0);
    CHECK(test, night_kit_open_cal(&edge_cal, &cal_data));
    night_ask ask = {.calendar = &cal_data, .calendar_state = NIGHT_READ, .shifts_state = NIGHT_READ};
    CHECK(test, !night_join(&ask, NULL, sizeof edge_out.place, &bytes) && bytes == 0);
    CHECK(test, !night_join(&ask, edge_out.place, sizeof edge_out.place, NULL));
}

static void t_shift_states_and_invalid_values(ctest_t *test) {
    static const char shift_msg[] = "Your own shift could not be read just now. Load the page again.";
    CHECK(test, edge_collect(edge_fill_simple_cal, NULL, &edge_cal));
    CHECK(test, edge_collect(edge_fill_empty, NULL, &edge_shifts));
    CHECK(test, edge_state_says(NIGHT_READ, NIGHT_FAILED, shift_msg));
    CHECK(test, edge_state_says(NIGHT_READ, NIGHT_NOT_FOR_YOU, "\"troubles\":[]"));
    CHECK(test, edge_state_says(NIGHT_READ, 0, shift_msg));
    CHECK(test, edge_state_says(NIGHT_READ, 9, shift_msg));
    CHECK(test, edge_state_says(NIGHT_READ, NIGHT_READ, "\"troubles\":[]"));
}

static void t_calendar_states_and_invalid_values(ctest_t *test) {
    static const char cal_msg[] = "The events of this night could not be read just now. Load the page again.";
    CHECK(test, edge_collect(edge_fill_simple_cal, NULL, &edge_cal));
    CHECK(test, edge_collect(edge_fill_empty, NULL, &edge_shifts));
    CHECK(test, edge_state_says(NIGHT_FAILED, NIGHT_FAILED, cal_msg));
    CHECK(test, edge_state_says(NIGHT_NOT_FOR_YOU, NIGHT_READ, cal_msg));
    CHECK(test, edge_state_says(0, NIGHT_READ, cal_msg));
    CHECK(test, edge_state_says(9, NIGHT_READ, cal_msg));
}

static void edge_fill_no_night_row(rows *builder, const void *subject) {
    edge_event_spec spec = {"ev-1", "Orphan", "22:00 to 04:00", 0};
    (void)subject;
    edge_put_cal_event(builder, &spec);
}

static void edge_fill_only_rest(rows *builder, const void *subject) {
    (void)subject;
    rows_rest(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT, 1);
}

static bool edge_only_cal_failed(rows_data *cal_data) {
    night_ask ask = {.calendar = cal_data, .calendar_state = NIGHT_READ, .shifts_state = NIGHT_FAILED};
    const char *json = NULL;
    if (!night_kit_run_join(&ask, &edge_out)) return false;
    json = night_kit_to_json(&edge_out);
    return night_kit_json_has(json, "The events of this night could not be read just now. Load the page again.") &&
           !night_kit_json_has(json, "Your own shift");
}

static void t_empty_cal_and_missing_night_row_fail_calendar(ctest_t *test) {
    rows_data cal_data;
    CHECK(test, edge_collect(edge_fill_empty, NULL, &edge_cal));
    CHECK(test, night_kit_open_cal(&edge_cal, &cal_data));
    CHECK(test, edge_only_cal_failed(&cal_data));
    CHECK(test, edge_collect(edge_fill_only_rest, NULL, &edge_cal));
    CHECK(test, night_kit_open_cal(&edge_cal, &cal_data));
    CHECK(test, edge_only_cal_failed(&cal_data));
    CHECK(test, edge_collect(edge_fill_no_night_row, NULL, &edge_cal));
    cal_data = (rows_data){.tail = edge_cal.place, .bytes = edge_cal.bytes, .table = &calendar_view_night_table};
    CHECK(test, edge_only_cal_failed(&cal_data));
}

static void edge_fill_rest_cal(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, 20791);
    rows_rest(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT, 2);
}

static void edge_fill_dup_troubles(rows *builder, const void *subject) {
    static const edge_shift_spec specs[4] = {
        {"sh-1", "ev-9", "Afterparty", 20791},
        {"sh-2", "ev-9", "Afterparty", 20791},
        {"sh-3", "ev-10", "Afterparty", 20791},
        {"sh-4", "ev-11", "LateSet", 20791},
    };
    (void)subject;
    for (uint32_t index = 0; index < 4; index++) edge_put_shift(builder, &specs[index]);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("sh-5"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("ev-12"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_STATE, core_str_from_cstr("gone"));
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("sh-6"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("ev-13"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TITLE, core_str_from_cstr("GoneSet"));
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT, 20791);
    rows_text_data(builder, VIEW_SHIFTS_KEY_STATE, core_str_from_cstr("gone"));
}

static bool edge_seen_once(const char *json, const char *needle) {
    const char *first = strstr(json, needle);
    return first != NULL && strstr(first + 1, needle) == NULL;
}

static const char *edge_dup_troubles(void) {
    if (!edge_collect(edge_fill_rest_cal, NULL, &edge_cal) || !edge_collect(edge_fill_dup_troubles, NULL, &edge_shifts)) return "not collected";
    return edge_join(NIGHT_READ, NIGHT_READ, true) ? night_kit_to_json(&edge_out) : "not joined";
}

static void t_duplicate_troubles_appear_once_each(ctest_t *test) {
    const char *json = edge_dup_troubles();
    CHECK(test, edge_seen_once(json, "Afterparty"));
    CHECK(test, edge_seen_once(json, "LateSet"));
    CHECK(test, !night_kit_json_has(json, "GoneSet"));
    CHECK(test, edge_seen_once(json, "You have a shift on this night, but its event is no longer in the calendar."));
    CHECK(test, !night_kit_json_has(json, "You have a shift whose event is no longer in the calendar."));
    CHECK(test, night_kit_json_has(json, "\"id\":\"trouble-2\""));
    CHECK(test, night_kit_json_has(json, "\"id\":\"trouble-3\""));
}

static void edge_fill_rule_nine_cal(rows *builder, const void *subject) {
    edge_event_spec empty_ev = {"", "EmptyId", "20:00", 0};
    edge_event_spec winner = {"dup-ev", "Winner", "21:00 to 23:00", 0};
    edge_event_spec loser = {"dup-ev", "Loser", "22:00 to 00:00", 1};
    edge_event_spec done = {"over-ev", "Done", "10:00 to 12:00", 1};
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, 20791);
    edge_put_cal_event(builder, &empty_ev);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("bad-over"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_OVER, core_str_from_cstr("yes"));
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_ROW, 42);
    edge_put_cal_event(builder, &winner);
    edge_put_cal_event(builder, &loser);
    edge_put_cal_event(builder, &done);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("over-no-shift"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr("NoShift"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, 1);
}

static void edge_fill_rule_nine_shifts(rows *builder, const void *subject) {
    edge_shift_spec dup_sh = {"dup-sh", "dup-ev", "Winner", 20791};
    edge_shift_spec empty_sh = {"", "dup-ev", "Winner", 20791};
    edge_shift_spec over_one = {"ov-1", "over-ev", "Done", 20791};
    (void)subject;
    edge_put_shift(builder, &dup_sh);
    edge_put_shift(builder, &dup_sh);
    edge_put_shift(builder, &empty_sh);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("text-digits-night"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("dup-ev"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_NIGHT, core_str_from_cstr("20791"));
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("bad-night"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("dup-ev"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_NIGHT, core_str_from_cstr("not-a-day"));
    edge_put_shift(builder, &over_one);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("ov-2"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("over-ev"));
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT, 20791);
    rows_text_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, core_str_from_cstr("Second work"));
}

static bool edge_has_all(const char *json, const char *const items[], uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!night_kit_json_has(json, items[index])) return false;
    }
    return true;
}

static bool edge_has_none(const char *json, const char *const items[], uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (night_kit_json_has(json, items[index])) return false;
    }
    return true;
}

static void t_rule_nine_skips_bad_and_dup_events(ctest_t *test) {
    static const char *const wanted[4] = {
        "\"title\":\"Winner\"", "\"id\":\"bad-over\"", "\"id\":\"42\"", "\"id\":\"dup-ev\""
    };
    static const char *const absent[3] = {"Loser", "EmptyId", "bad-night"};
    const char *json = NULL;
    CHECK(test, edge_collect(edge_fill_rule_nine_cal, NULL, &edge_cal));
    CHECK(test, edge_collect(edge_fill_rule_nine_shifts, NULL, &edge_shifts));
    CHECK(test, edge_join(NIGHT_READ, NIGHT_READ, true));
    json = night_kit_to_json(&edge_out);
    CHECK(test, edge_has_all(json, wanted, 4));
    CHECK(test, edge_has_none(json, absent, 3));
}

static void t_rule_nine_over_shift_rules(ctest_t *test) {
    const char *json = NULL;
    CHECK(test, edge_collect(edge_fill_rule_nine_cal, NULL, &edge_cal));
    CHECK(test, edge_collect(edge_fill_rule_nine_shifts, NULL, &edge_shifts));
    CHECK(test, edge_join(NIGHT_READ, NIGHT_READ, true));
    json = night_kit_to_json(&edge_out);
    CHECK(test, night_kit_json_has(json, "\"work\":[{\"heading\":\"You work\",\"mine\":[{\"text\":\"barman\"},{\"text\":\"Second work\"}]}]"));
    CHECK(test, night_kit_json_has(json, "\"id\":\"over-no-shift\",\"head_first\":[],\"head_more\":[{\"title\":\"NoShift\"}]"));
    CHECK(test, !night_kit_json_has(json, "\"title\":\"NoShift\",\"time_words\""));
}

static void edge_fill_hostile_cal(rows *builder, const void *subject) {
    static const char hostile[] = "A\x01\"B\\\xFF" "C";
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, 20791);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("first-1"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr("First"));
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("hostile-1"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, (core_str_t){hostile, sizeof hostile - 1});
}

static void t_hostile_bytes_pass_through_unchanged(ctest_t *test) {
    static const unsigned char wanted[] = {'A', 0x01, '"', 'B', '\\', 0xFF, 'C'};
    rows_data out_data;
    rows_place root = {0};
    bool found = false;
    CHECK(test, edge_collect(edge_fill_hostile_cal, NULL, &edge_cal));
    CHECK(test, edge_collect(edge_fill_empty, NULL, &edge_shifts));
    CHECK(test, edge_join(NIGHT_READ, NIGHT_READ, true));
    CHECK(test, rows_data_open(&out_data, edge_out.place, edge_out.bytes, &night_plan_table));
    CHECK(test, rows_data_next(&out_data, &root));
    for (uint32_t offset = 0; offset + sizeof wanted <= edge_out.bytes; offset++) {
        if (memcmp(edge_out.place + offset, wanted, sizeof wanted) == 0) found = true;
    }
    CHECK(test, found);
}

static void edge_seed_heavy_event(uint32_t number) {
    char start[32];
    char end[32];
    venue_calendar_content_entry *content = NULL;
    (void)snprintf(start, sizeof start, "2026-12-04 %02u:00:00", 12u + number);
    (void)snprintf(end, sizeof end, "2026-12-04 %02u:30:00", 12u + number);
    night_kit_event_spec spec = {number, start, end, "LongEventName012345678901234567890123456789", 1, 0, {0}};
    (void)night_kit_add_event(&spec);
    content = night_kit_add_content(number);
    memset(edge_djs, 'D', 240);
    edge_djs[240] = 0;
    memset(edge_body, 'B', 280);
    edge_body[280] = 0;
    memset(edge_dress, 'R', 160);
    edge_dress[160] = 0;
    night_kit_set_djs(content, edge_djs);
    night_kit_set_short(content, edge_body);
    night_kit_set_dress(content, edge_dress);
    if (number == 1) {
        for (uint32_t index = 0; index < 16; index++) night_kit_add_ticket(content, "TicketLongName01", 1500, 1);
    }
}

static bool edge_seed_heavy_night(void) {
    night_kit_reset();
    for (uint32_t number = 1; number <= 8; number++) edge_seed_heavy_event(number);
    for (uint32_t index = 0; index < 40; index++) {
        night_kit_shift_spec shift = {(index / 5u) + 1u, NIGHT_KIT_POS_BARMAN, (uint8_t)((index % 5u) + 1u), 0, 0,
                                      NIGHT_KIT_PERSON_SAM};
        night_kit_add_shift(&shift);
    }
    return night_kit_collect_cal("2026-12-04", "2026-12-04 10:00:00", &edge_cal) &&
           night_kit_collect_shifts(NIGHT_KIT_PERSON_SAM, "2026-12-04", "2026-12-04 10:00:00", &edge_shifts);
}

static void t_heavy_night_fits_and_one_byte_short_refuses(ctest_t *test) {
    rows_data cal_data;
    rows_data shift_data;
    uint32_t needed = 0;
    uint32_t bytes = 0;
    CHECK(test, edge_seed_heavy_night());
    CHECK(test, night_kit_open_cal(&edge_cal, &cal_data) && night_kit_open_shifts(&edge_shifts, &shift_data));
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .calendar_state = NIGHT_READ,
                     .shifts_state = NIGHT_READ, .one_night = true};
    CHECK(test, night_join(&ask, edge_guard, 65488, &needed));
    CHECK(test, needed > 0 && needed <= 65488);
    edge_guard[needed - 1] = 0xA5;
    CHECK(test, !night_join(&ask, edge_guard, needed - 1, &bytes));
    CHECK(test, bytes == 0 && edge_guard[needed - 1] == 0xA5);
}

static uint32_t night_edge_count(const char *haystack, const char *needle) {
    uint32_t found = 0;
    const char *cursor = haystack;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        found++;
        cursor += strlen(needle);
    }
    return found;
}

static const char *night_edge_join_json(ctest_t *test, const night_ask *ask) {
    CHECK(test, night_kit_run_join(ask, &edge_out));
    return night_kit_to_json(&edge_out);
}

static void t_every_failed_read_says_load_the_page_again_once(ctest_t *test) {
    static const char way_out[] = "Load the page again.";
    rows_data cal_data;
    rows_data shift_data;
    const char *json = NULL;
    CHECK(test, edge_collect(edge_fill_simple_cal, NULL, &edge_cal) && edge_collect(edge_fill_empty, NULL, &edge_shifts));
    CHECK(test, night_kit_open_cal(&edge_cal, &cal_data) && night_kit_open_shifts(&edge_shifts, &shift_data));
    night_ask ask = {.calendar = &cal_data, .shifts = &shift_data, .calendar_state = NIGHT_FAILED, .shifts_state = NIGHT_READ};
    json = night_edge_join_json(test, &ask);
    CHECK_EQ_U64(test, night_edge_count(json, way_out), 1);
    ask.calendar_state = NIGHT_READ;
    ask.shifts_state = NIGHT_FAILED;
    ask.running_state = NIGHT_FAILED;
    json = night_edge_join_json(test, &ask);
    CHECK_EQ_U64(test, night_edge_count(json, way_out), 1);
    CHECK(test, night_kit_json_has(json, "Whether an earlier event is still running could not be read just now. Load the page again."));
    CHECK(test, night_kit_json_has(json, "\"Your own shift could not be read just now.\""));
    ask.running_state = NIGHT_NOT_ASKED;
    json = night_edge_join_json(test, &ask);
    CHECK_EQ_U64(test, night_edge_count(json, way_out), 1);
    CHECK(test, night_kit_json_has(json, "Your own shift could not be read just now. Load the page again."));
}

CTEST_SUITE("night_edge",
            {"every_failed_read_says_load_the_page_again_once", t_every_failed_read_says_load_the_page_again_once},
            {"null_args_return_false", t_null_args_return_false},
            {"shift_states_and_invalid_values", t_shift_states_and_invalid_values},
            {"calendar_states_and_invalid_values", t_calendar_states_and_invalid_values},
            {"empty_cal_and_missing_night_row", t_empty_cal_and_missing_night_row_fail_calendar},
            {"duplicate_troubles_appear_once_each", t_duplicate_troubles_appear_once_each},
            {"rule_nine_skips_bad_and_dup_events", t_rule_nine_skips_bad_and_dup_events},
            {"rule_nine_over_shift_rules", t_rule_nine_over_shift_rules},
            {"hostile_bytes_pass_through", t_hostile_bytes_pass_through_unchanged},
            {"heavy_night_fits_and_guard_byte", t_heavy_night_fits_and_one_byte_short_refuses})
