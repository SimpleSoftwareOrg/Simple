#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_day_stage.h"
#include "ctest/ctest.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { DAY_ID_BYTES = 64, DAY_ANSWER_BYTES = 65488, DAY_ARENA_BYTES = 65536, DAY_ROWS = 40 };

static face_day_stage *day_stage;
static face_day_scratch day_scratch;
static _Alignas(16) unsigned char day_place[DAY_ANSWER_BYTES];
static _Alignas(16) unsigned char day_arena[DAY_ARENA_BYTES];
static face_day_answer day_answer;
static const char day_first_id[] = "02000000-0000-0000-0000-000000000000";
static venue_calendar_calendar day_calendar_before;
static shifts_roster day_roster_before;

static bool day_collect(face_day_ask ask, const char *arguments) {
    face_day_from from = {.context = day_stage, .state = face_day_stage_state, .scratch = &day_scratch};
    core_arena_t arena;
    if (arguments != NULL) {
        if (!core_arena_init(&arena, day_arena, sizeof day_arena)) return false;
        if (json_parse(&arena, core_str_from_cstr(arguments), NULL, (json_output_t){&ask.arguments, NULL}) != JSON_OK) return false;
    }
    if (ask.rows == 0) ask.rows = DAY_ROWS;
    day_answer = (face_day_answer){.place = day_place, .capacity = sizeof day_place, .bytes = 1, .before = 1};
    return face_collect_day(&from, &ask, &day_answer);
}

static bool day_mine(const char *day, int32_t hour, const char *arguments) {
    return day_collect((face_day_ask){.look = &club_look_shifts_mine, .now_utc = face_day_stage_utc(day, hour), .person = STAGE_ANNA}, arguments);
}

static bool day_upcoming(const char *day, int32_t hour, const char *arguments) {
    return day_collect((face_day_ask){.look = &club_look_calendar_upcoming, .now_utc = face_day_stage_utc(day, hour)}, arguments);
}

static bool day_night(const char *arguments) {
    return day_collect((face_day_ask){.look = &club_look_calendar_night, .now_utc = face_day_stage_utc("2027-01-15", 22)}, arguments);
}

static bool day_holds(const char *words) {
    size_t length = strlen(words);
    for (uint32_t index = 0; index + length <= day_answer.bytes; index++) {
        if (memcmp(day_place + index, words, length) == 0) return true;
    }
    return false;
}

static uint32_t day_rows(const rows_table *table) {
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0;
    if (!rows_data_open(&data, day_answer.place, day_answer.bytes, table)) return UINT32_MAX;
    while (rows_data_next(&data, &place)) count++;
    return count;
}

static void t_the_looks_are_sound(ctest_t *test) {
    CHECK_EQ_U64(test, face_look_check(&club_look_calendar_upcoming), FACE_SOUND);
    CHECK_EQ_U64(test, face_look_check(&club_look_calendar_night), FACE_SOUND);
    CHECK_EQ_U64(test, face_look_check(&club_look_calendar_line_up_due), FACE_SOUND);
    CHECK_EQ_U64(test, face_look_check(&club_look_shifts_mine), FACE_SOUND);
    CHECK(test, strcmp(club_look_calendar_upcoming.read, "calendar.upcoming") == 0);
    CHECK(test, strcmp(club_look_calendar_night.read, "calendar.night") == 0);
    CHECK(test, strcmp(club_look_calendar_line_up_due.read, "calendar.line_up_due") == 0);
    CHECK(test, strcmp(club_look_shifts_mine.read, "shifts.mine") == 0);
    CHECK_EQ_U64(test, club_look_calendar_upcoming.arguments[0].most, CALENDAR_LIMIT_MAX);
}

static void t_one_night_has_the_events_of_that_night(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_night("{\"night\":\"2027-01-16\"}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_night_table), 1);
    CHECK(test, day_holds("Velvet Hour"));
    CHECK(test, day_holds("Quiet Garden"));
    CHECK(test, !day_holds("Lantern Night"));
}

static void t_tonight_and_the_next_shifts_ask_different_nights(ctest_t *test) {
    face_day_ask next = {.look = &club_look_shifts_mine, .now_utc = face_day_stage_utc("2027-01-15", 21), .person = STAGE_ANNA, .tonight_drawn = true};
    day_stage = face_day_stage_begin();
    CHECK(test, day_mine("2027-01-15", 21, "{\"night\":\"2027-01-15\"}"));
    CHECK(test, day_holds("Lantern Night"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 1);
    CHECK(test, day_collect(next, "{\"days\":7}"));
    CHECK(test, !day_holds("Lantern Night"));
    CHECK(test, day_holds("Velvet Hour"));
    CHECK(test, day_holds("Glass Harbour"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 3);
    CHECK(test, day_collect(next, "{\"days\":6}"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 2);
}

static void t_a_page_without_tonight_begins_with_tonight(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":7}"));
    CHECK(test, day_holds("Lantern Night"));
    CHECK(test, !day_holds("Glass Harbour"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 3);
}

static void t_the_next_shift_is_one_row_after_tonight(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_mine("2027-01-15", 21, "{\"next\":1}"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 1);
    CHECK(test, day_holds("Velvet Hour") && !day_holds("Lantern Night"));
    CHECK(test, day_mine("2027-01-16", 6, "{\"next\":1}") && day_holds("Velvet Hour"));
    CHECK(test, day_mine("2027-01-17", 12, "{\"next\":1}") && day_holds("Glass Harbour"));
    CHECK(test, day_mine("2027-05-01", 12, "{\"next\":1}"));
    CHECK_EQ_U64(test, day_answer.bytes, 0);
}

static void t_the_next_shift_is_the_earliest_of_any_order(ctest_t *test) {
    day_stage = face_day_stage_begin();
    face_day_stage_move(STAGE_TODAY, "2027-01-28", 21, 6);
    face_day_stage_move(STAGE_TOMORROW, "2027-01-24", 21, 6);
    face_day_stage_move(STAGE_TOMORROW_LATE, "2027-01-21", 21, 6);
    CHECK(test, day_mine("2027-01-15", 21, "{\"next\":1}") && day_rows(&view_shifts_mine_table) == 1);
    CHECK(test, day_holds("Quiet Garden") && !day_holds("Velvet Hour") && !day_holds("Glass Harbour"));
}

static void t_a_shift_only_tonight_is_no_next_shift(ctest_t *test) {
    day_stage = face_day_stage_begin();
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) {
        if (event != STAGE_TODAY) memset(&day_stage->roster.event[event], 0, sizeof day_stage->roster.event[event]);
    }
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":7}") && day_holds("Lantern Night"));
    CHECK(test, day_mine("2027-01-15", 21, "{\"next\":1}"));
    CHECK_EQ_U64(test, day_answer.bytes, 0);
}

static void t_the_shifts_go_on_after_a_row(ctest_t *test) {
    char digits[ROWS_DIGITS_BYTES];
    char kept[DAY_ID_BYTES];
    rows_data data;
    rows_place place = {0};
    face_day_ask ask = {.look = &club_look_shifts_mine, .now_utc = face_day_stage_utc("2027-01-15", 21), .person = STAGE_ANNA};
    day_stage = face_day_stage_begin();
    CHECK(test, day_collect(ask, "{\"days\":7}"));
    CHECK(test, rows_data_open(&data, day_answer.place, day_answer.bytes, &view_shifts_mine_table) && rows_data_next(&data, &place));
    core_str_t number = rows_data_text(&data, place, core_str_from_cstr("id"), digits);
    CHECK(test, number.len > 0 && number.len < sizeof kept);
    memcpy(kept, number.ptr, number.len);
    ask.after = (core_str_t){kept, number.len};
    CHECK(test, day_collect(ask, "{\"days\":7}"));
    CHECK(test, !day_answer.gone && !day_holds("Lantern Night"));
    CHECK_EQ_U64(test, day_answer.before, 1);
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 2);
}

static void t_the_night_changes_at_seven(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_mine("2027-01-16", 6, "{\"days\":1}"));
    CHECK(test, day_holds("Lantern Night"));
    CHECK(test, day_mine("2027-01-16", 7, "{\"days\":1}"));
    CHECK(test, !day_holds("Lantern Night"));
    CHECK(test, day_holds("Quiet Garden"));
}

static bool day_works(const char *day, int32_t hour, uint32_t person) {
    static face_day_scratch scratch;
    face_day_from from = {.context = day_stage, .state = face_day_stage_state, .scratch = &scratch};
    return face_day_works_tonight(&from, &(face_day_ask){.now_utc = face_day_stage_utc(day, hour), .person = person});
}

static void t_who_works_tonight_is_known_until_seven(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_works("2027-01-15", 21, STAGE_ANNA) && day_works("2027-01-16", 6, STAGE_ANNA));
    CHECK(test, !day_works("2027-01-18", 21, STAGE_ANNA) && !day_works("2027-01-15", 21, 99));
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, !day_works("2027-01-15", 21, STAGE_ANNA));
    day_stage->without = "staff.roster";
    CHECK(test, !day_works("2027-01-16", 21, STAGE_ANNA));
}

static void t_a_party_that_still_runs_after_seven_comes_without_a_night(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_mine("2027-01-15", 8, "{\"night\":\"2027-01-15\"}"));
    CHECK(test, !day_holds("Paper Moon"));
    CHECK(test, day_mine("2027-01-15", 8, NULL));
    CHECK(test, day_holds("Paper Moon"));
    CHECK(test, day_upcoming("2027-01-15", 8, NULL));
    CHECK(test, day_holds("Paper Moon"));
    CHECK(test, day_upcoming("2027-01-15", 10, NULL));
    CHECK(test, !day_holds("Paper Moon"));
}

static void t_two_shifts_at_one_time_say_so(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_mine("2027-01-15", 21, "{\"night\":\"2027-01-16\"}"));
    CHECK(test, day_holds("Overlaps Quiet Garden, from 23:00.") && day_holds("Overlaps Velvet Hour, until 00:00."));
    CHECK(test, day_mine("2027-01-15", 21, "{\"night\":\"2027-01-15\"}"));
    CHECK(test, !day_holds("verlaps "));
}

static void t_everybody_gets_their_own_shifts_and_no_pay(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_shifts_mine, .now_utc = face_day_stage_utc("2027-01-15", 21), .person = STAGE_BORIS};
    uint64_t mark = STAGE_PAY;
    char bytes[sizeof mark + 1] = {0};
    day_stage = face_day_stage_begin();
    CHECK(test, day_collect(ask, "{\"days\":31}"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 1);
    CHECK(test, day_holds("Door"));
    memcpy(bytes, &mark, 3);
    CHECK(test, !day_holds(bytes));
    ask.person = 0;
    CHECK(test, !day_collect(ask, "{\"days\":31}"));
}

static void t_the_coming_nights_have_a_limit_and_a_beginning(ctest_t *test) {
    const face_day_ask one = {.look = &club_look_calendar_upcoming, .now_utc = face_day_stage_utc("2027-01-15", 21), .rows = 1};
    day_stage = face_day_stage_begin();
    CHECK(test, day_upcoming("2027-01-15", 21, "{\"limit\":2}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_upcoming_table), 2);
    CHECK(test, day_holds("Lantern Night"));
    CHECK(test, day_upcoming("2027-01-15", 21, "{\"limit\":2,\"later\":1}"));
    CHECK(test, !day_holds("Lantern Night"));
    CHECK(test, day_holds("Quiet Garden"));
    CHECK(test, day_upcoming("2027-01-15", 8, "{\"later\":0}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_upcoming_table), 5);
    CHECK(test, day_holds("Lantern Night") && day_holds("Paper Moon"));
    CHECK(test, day_collect(one, "{\"limit\":50}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_upcoming_table), 1);
}

static void t_a_list_goes_on_after_a_row_and_says_when_it_is_gone(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_calendar_upcoming, .now_utc = face_day_stage_utc("2027-01-15", 21),
                        .after = core_str_from_cstr(day_first_id)};
    day_stage = face_day_stage_begin();
    CHECK(test, day_collect(ask, NULL));
    CHECK(test, !day_answer.gone);
    CHECK_EQ_U64(test, day_answer.before, 1);
    CHECK(test, !day_holds("Lantern Night"));
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, day_collect(ask, NULL));
    CHECK(test, day_answer.gone);
    CHECK_EQ_U64(test, day_answer.before, 0);
    CHECK(test, day_holds("Velvet Hour"));
    ask.look = &club_look_shifts_mine;
    ask.person = STAGE_ANNA;
    CHECK(test, day_collect(ask, NULL));
    CHECK(test, day_answer.gone);
}

static void t_a_state_that_is_missing_or_of_another_size_is_not_read(ctest_t *test) {
    static const char *const names[] = {"venue.calendar", "venue.calendar_content", "venue.people", "staff.roster"};
    static const bool night[] = {true, true, false, false};
    static const bool mine[] = {true, false, true, true};
    static const bool upcoming[] = {true, false, false, false};
    for (uint32_t index = 0; index < 8; index++) {
        uint32_t state = index % 4;
        day_stage = face_day_stage_begin();
        if (index < 4) day_stage->without = names[state];
        if (index >= 4) day_stage->short_by_one = names[state];
        CHECK(test, day_night("{\"night\":\"2027-01-16\"}") != night[state]);
        CHECK(test, day_mine("2027-01-15", 21, "{\"days\":14}") != mine[state]);
        CHECK(test, day_upcoming("2027-01-15", 21, NULL) != upcoming[state]);
        CHECK_EQ_U64(test, day_stage->strange, 0);
    }
}

static void t_an_event_that_goes_is_gone_in_both_reads(ctest_t *test) {
    day_stage = face_day_stage_begin();
    CHECK(test, day_night("{\"night\":\"2027-01-15\"}") && day_holds("Lantern Night"));
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, day_night("{\"night\":\"2027-01-15\"}") && !day_holds("Lantern Night"));
    CHECK(test, day_mine("2027-01-15", 21, "{\"night\":\"2027-01-15\"}"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 1);
    CHECK(test, day_holds("This event is no longer in the calendar.") && !day_holds("Lantern Night"));
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":14}"));
    CHECK(test, day_holds("This event is no longer in the calendar."));
}

static void t_wrong_arguments_are_refused(ctest_t *test) {
    static const char *const nights[] = {"{}", "{\"date\":\"2027-01-16\"}",
                                         "{\"night\":\"2027-02-30\"}", "{\"night\":20468}", "{\"night\":\"\"}", "{\"night\":\"1970-01-01\"}",
                                         "{\"night\":\"tonight\"}"};
    static const char *const mine[] = {"{\"days\":0}", "{\"days\":63}", "{\"days\":-1}", "{\"days\":\"7\"}", "{\"days\":4294967297}",
                                       "{\"night\":\"1970-01-01\"}", "{\"night\":7}", "{\"night\":\"2027-01-15\",\"days\":7}",
                                       "{\"next\":0}", "{\"next\":2}", "{\"next\":\"1\"}", "{\"next\":1,\"days\":7}", "{\"next\":1,\"night\":\"2027-01-15\"}"};
    static const char *const coming[] = {"{\"limit\":0}", "{\"limit\":51}", "{\"limit\":\"5\"}", "{\"later\":2}", "{\"later\":\"1\"}"};
    day_stage = face_day_stage_begin();
    for (uint32_t index = 0; index < sizeof nights / sizeof *nights; index++) CHECK(test, !day_night(nights[index]));
    for (uint32_t index = 0; index < sizeof mine / sizeof *mine; index++) CHECK(test, !day_mine("2027-01-15", 21, mine[index]));
    for (uint32_t index = 0; index < sizeof coming / sizeof *coming; index++) CHECK(test, !day_upcoming("2027-01-15", 21, coming[index]));
    CHECK_EQ_U64(test, day_answer.bytes, 0);
    CHECK_EQ_U64(test, day_answer.before, 0);
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":62}"));
}

static void t_what_is_not_asked_right_is_not_read(ctest_t *test) {
    face_look other = club_look_shifts_mine;
    day_stage = face_day_stage_begin();
    face_day_from from = {.context = day_stage, .state = face_day_stage_state, .scratch = &day_scratch};
    face_day_ask ask = {.look = &club_look_shifts_mine, .now_utc = face_day_stage_utc("2027-01-15", 21), .person = STAGE_ANNA, .rows = 1};
    CHECK(test, !day_collect((face_day_ask){.look = &other, .person = STAGE_ANNA}, NULL));
    CHECK(test, !day_collect((face_day_ask){0}, NULL));
    CHECK(test, !face_collect_day(&from, NULL, &day_answer));
    CHECK(test, !face_collect_day(NULL, &ask, &day_answer));
    CHECK(test, !face_collect_day(&from, &ask, NULL));
    from.scratch = NULL;
    CHECK(test, !face_collect_day(&from, &ask, &day_answer));
    from = (face_day_from){.context = day_stage, .scratch = &day_scratch};
    CHECK(test, !face_collect_day(&from, &ask, &day_answer));
    from.state = face_day_stage_state;
    day_answer.capacity = 8;
    CHECK(test, !face_collect_day(&from, &ask, &day_answer));
    CHECK_EQ_U64(test, day_answer.bytes, 0);
}

static void t_a_read_changes_no_state(ctest_t *test) {
    day_stage = face_day_stage_begin();
    day_calendar_before = day_stage->calendar;
    day_roster_before = day_stage->roster;
    CHECK(test, day_night("{\"night\":\"2027-01-16\"}"));
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":31}"));
    CHECK(test, day_upcoming("2027-01-15", 21, NULL));
    CHECK(test, memcmp(&day_stage->calendar, &day_calendar_before, sizeof day_calendar_before) == 0);
    CHECK(test, memcmp(&day_stage->roster, &day_roster_before, sizeof day_roster_before) == 0);
}

static void t_line_up_due_is_for_owners_only(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_calendar_line_up_due, .now_utc = face_day_stage_utc("2027-01-15", 21)};
    day_stage = face_day_stage_begin();
    CHECK(test, !day_collect(ask, NULL));
    ask.owner = true;
    ask.viewer = true;
    CHECK(test, !day_collect(ask, NULL));
    ask.viewer = false;
    CHECK(test, day_collect(ask, NULL));
    CHECK(test, day_rows(&calendar_view_line_up_due_table) > 0);
    day_stage->without = "venue.calendar_content";
    CHECK(test, !day_collect(ask, NULL));
}

CTEST_SUITE("face_collect_day", {"the_looks_are_sound", t_the_looks_are_sound},
            {"one_night_has_the_events_of_that_night", t_one_night_has_the_events_of_that_night},
            {"tonight_and_the_next_shifts_ask_different_nights", t_tonight_and_the_next_shifts_ask_different_nights},
            {"a_page_without_tonight_begins_with_tonight", t_a_page_without_tonight_begins_with_tonight},
            {"the_next_shift_is_one_row_after_tonight", t_the_next_shift_is_one_row_after_tonight},
            {"the_next_shift_is_the_earliest_of_any_order", t_the_next_shift_is_the_earliest_of_any_order},
            {"a_shift_only_tonight_is_no_next_shift", t_a_shift_only_tonight_is_no_next_shift},
            {"the_shifts_go_on_after_a_row", t_the_shifts_go_on_after_a_row},
            {"the_night_changes_at_seven", t_the_night_changes_at_seven},
            {"who_works_tonight_is_known_until_seven", t_who_works_tonight_is_known_until_seven},
            {"a_party_that_still_runs_after_seven_comes_without_a_night", t_a_party_that_still_runs_after_seven_comes_without_a_night},
            {"two_shifts_at_one_time_say_so", t_two_shifts_at_one_time_say_so},
            {"everybody_gets_their_own_shifts_and_no_pay", t_everybody_gets_their_own_shifts_and_no_pay},
            {"the_coming_nights_have_a_limit_and_a_beginning", t_the_coming_nights_have_a_limit_and_a_beginning},
            {"a_list_goes_on_after_a_row_and_says_when_it_is_gone", t_a_list_goes_on_after_a_row_and_says_when_it_is_gone},
            {"a_state_that_is_missing_or_of_another_size_is_not_read", t_a_state_that_is_missing_or_of_another_size_is_not_read},
            {"an_event_that_goes_is_gone_in_both_reads", t_an_event_that_goes_is_gone_in_both_reads},
            {"wrong_arguments_are_refused", t_wrong_arguments_are_refused},
            {"what_is_not_asked_right_is_not_read", t_what_is_not_asked_right_is_not_read},
            {"a_read_changes_no_state", t_a_read_changes_no_state},
            {"line_up_due_is_for_owners_only", t_line_up_due_is_for_owners_only})
