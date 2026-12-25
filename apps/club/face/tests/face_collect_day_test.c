#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    DAY_ANSWER_BYTES = 65488,
    DAY_ARENA_BYTES = 65536,
    DAY_STATES = 5,
    DAY_ROWS = 40,
    DAY_ANNA = 1,
    DAY_BORIS = 2,
    DAY_BAR = 1,
    DAY_DOOR = 2,
    DAY_HOUR = 3600,
    DAY_ID_BYTES = 16,
    DAY_MARK = 90125
};
enum { NIGHT_YESTERDAY, NIGHT_TODAY, NIGHT_TOMORROW, NIGHT_TOMORROW_LATE, NIGHT_IN_A_WEEK, NIGHTS };

typedef struct day_state {
    const char *name;
    const void *place;
    size_t bytes;
} day_state;

typedef struct day_event {
    const char *title;
    const char *day;
    int32_t from_hour;
    int32_t hours;
} day_event;

static const day_event day_events[NIGHTS] = {
    [NIGHT_YESTERDAY] = {"Paper Moon", "2027-01-14", 22, 11},
    [NIGHT_TODAY] = {"Lantern Night", "2027-01-15", 22, 6},
    [NIGHT_TOMORROW] = {"Velvet Hour", "2027-01-16", 20, 4},
    [NIGHT_TOMORROW_LATE] = {"Quiet Garden", "2027-01-16", 23, 6},
    [NIGHT_IN_A_WEEK] = {"Glass Harbour", "2027-01-22", 22, 6},
};

static venue_calendar_calendar day_calendar;
static venue_calendar_content day_content;
static venue_people_people day_people;
static shifts_roster day_roster;
static face_day_scratch day_scratch;
static day_state day_states[DAY_STATES];
static const char *day_without;
static uint32_t day_other_size;
static _Alignas(16) unsigned char day_place[DAY_ANSWER_BYTES];
static _Alignas(16) unsigned char day_arena[DAY_ARENA_BYTES];
static face_day_answer day_answer;
static const char day_first_id[] = "02000000-0000-0000-0000-000000000000";
static venue_calendar_calendar day_calendar_before;
static shifts_roster day_roster_before;

static int64_t day_utc(const char *day, int32_t hour) {
    int32_t number = 0;
    if (!eutime_day_from_text(core_str_from_cstr(day), &number)) return 0;
    return eutime_local_to_utc(number, hour * DAY_HOUR, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void day_event_id(uint32_t event, uint8_t identity[DAY_ID_BYTES]) {
    memset(identity, 0, DAY_ID_BYTES);
    identity[0] = (event + 1) & UINT8_MAX;
}

static void day_stage_event(uint32_t event) {
    venue_calendar_entry *entry = &day_calendar.events[event];
    entry->used = 1;
    day_event_id(event, entry->core.event_id);
    entry->core.start_utc = day_utc(day_events[event].day, day_events[event].from_hour);
    entry->core.end_utc = entry->core.start_utc + (int64_t)day_events[event].hours * DAY_HOUR;
    entry->core.brand = 1;
    entry->core.status = VENUE_CALENDAR_STATUS_PUBLISHED;
    memcpy(entry->name, day_events[event].title, strlen(day_events[event].title));
    day_calendar.n_events++;
}

static void day_stage_shift(uint32_t event, uint8_t position, uint32_t person) {
    shifts_entry *entry = &day_roster.event[event];
    if (entry->n_rows == 0) {
        day_event_id(event, entry->identity);
        entry->start_utc = day_utc(day_events[event].day, day_events[event].from_hour);
        entry->end_utc = entry->start_utc + (int64_t)day_events[event].hours * DAY_HOUR;
        entry->state = 1;
        day_roster.n_events++;
    }
    entry->row[entry->n_rows] = (shifts_row){.position = position, .slot = 1, .flags = STAFF_ROW_PAY_FIXED, .person = person, .pay_cents = DAY_MARK};
    entry->n_rows++;
}

static void day_stage_person(uint32_t number, const char *name) {
    venue_people_person *person = &day_people.person[number - 1];
    person->number = number;
    person->active = 1;
    memcpy(person->name, name, strlen(name));
    day_people.n_people = number;
}

static void day_stage_position(uint8_t number, const char *name) {
    shifts_position *position = &day_roster.position[number - 1];
    position->number = number;
    position->pay_cents = SHIFTS_NO_PAY;
    memcpy(position->name, name, strlen(name));
}

static void day_begin(void) {
    memset(&day_calendar, 0, sizeof day_calendar);
    memset(&day_content, 0, sizeof day_content);
    memset(&day_people, 0, sizeof day_people);
    memset(&day_roster, 0, sizeof day_roster);
    for (uint32_t event = 0; event < NIGHTS; event++) day_stage_event(event);
    day_stage_person(DAY_ANNA, "Anna Example");
    day_stage_person(DAY_BORIS, "Boris Example");
    day_stage_position(DAY_BAR, "Bar");
    day_stage_position(DAY_DOOR, "Door");
    for (uint32_t event = 0; event < NIGHTS; event++) day_stage_shift(event, DAY_BAR, DAY_ANNA);
    day_stage_shift(NIGHT_TOMORROW, DAY_DOOR, DAY_BORIS);
    day_states[0] = (day_state){"venue.calendar", &day_calendar, sizeof day_calendar};
    day_states[1] = (day_state){"venue.calendar_content", &day_content, sizeof day_content};
    day_states[2] = (day_state){"venue.people", &day_people, sizeof day_people};
    day_states[3] = (day_state){"staff.roster", &day_roster, sizeof day_roster};
    day_states[4] = (day_state){0};
    day_without = "";
    day_other_size = 0;
}

static const void *day_state_of(void *context, const char *name, size_t bytes) {
    const day_state *states = context;
    if (strcmp(name, day_without) == 0) return NULL;
    for (uint32_t index = 0; states[index].name != NULL; index++) {
        if (strcmp(states[index].name, name) == 0) return states[index].bytes == bytes ? states[index].place : NULL;
    }
    day_other_size++;
    return NULL;
}

static bool day_collect(face_day_ask ask, const char *arguments) {
    face_day_from from = {.context = day_states, .state = day_state_of, .scratch = &day_scratch};
    core_arena_t arena;
    if (arguments != NULL) {
        if (!core_arena_init(&arena, day_arena, sizeof day_arena)) return false;
        if (json_parse(&arena, core_str_from_cstr(arguments), NULL, &ask.arguments, NULL) != JSON_OK) return false;
    }
    if (ask.rows == 0) ask.rows = DAY_ROWS;
    day_answer = (face_day_answer){.place = day_place, .capacity = sizeof day_place, .bytes = 1, .before = 1};
    return face_collect_day(&from, &ask, &day_answer);
}

static bool day_mine(const char *day, int32_t hour, const char *arguments) {
    return day_collect((face_day_ask){.look = &club_look_shifts_mine, .now_utc = day_utc(day, hour), .person = DAY_ANNA}, arguments);
}

static bool day_upcoming(const char *day, int32_t hour, const char *arguments) {
    return day_collect((face_day_ask){.look = &club_look_calendar_upcoming, .now_utc = day_utc(day, hour)}, arguments);
}

static bool day_night(const char *arguments) {
    return day_collect((face_day_ask){.look = &club_look_calendar_night, .now_utc = day_utc("2027-01-15", 22)}, arguments);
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
    CHECK_EQ_U64(test, face_look_check(&club_look_shifts_mine), FACE_SOUND);
    CHECK(test, strcmp(club_look_calendar_upcoming.read, "calendar.upcoming") == 0);
    CHECK(test, strcmp(club_look_calendar_night.read, "calendar.night") == 0);
    CHECK(test, strcmp(club_look_shifts_mine.read, "shifts.mine") == 0);
    CHECK_EQ_U64(test, club_look_calendar_upcoming.arguments[0].most, CALENDAR_LIMIT_MAX);
}

static void t_one_night_has_the_events_of_that_night(ctest_t *test) {
    day_begin();
    CHECK(test, day_night("{\"date\":\"2027-01-16\"}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_night_table), 1);
    CHECK(test, day_holds("Velvet Hour"));
    CHECK(test, day_holds("Quiet Garden"));
    CHECK(test, !day_holds("Lantern Night"));
}

static void t_tonight_and_the_next_shifts_ask_different_nights(ctest_t *test) {
    face_day_ask next = {.look = &club_look_shifts_mine, .now_utc = day_utc("2027-01-15", 21), .person = DAY_ANNA, .tonight_drawn = true};
    day_begin();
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
    day_begin();
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":7}"));
    CHECK(test, day_holds("Lantern Night"));
    CHECK(test, !day_holds("Glass Harbour"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 3);
}

static void t_the_night_changes_at_seven(ctest_t *test) {
    day_begin();
    CHECK(test, day_mine("2027-01-16", 6, "{\"days\":1}"));
    CHECK(test, day_holds("Lantern Night"));
    CHECK(test, day_mine("2027-01-16", 7, "{\"days\":1}"));
    CHECK(test, !day_holds("Lantern Night"));
    CHECK(test, day_holds("Quiet Garden"));
}

static void t_a_party_that_still_runs_after_seven_comes_without_a_night(ctest_t *test) {
    day_begin();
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
    day_begin();
    CHECK(test, day_mine("2027-01-15", 21, "{\"night\":\"2027-01-16\"}"));
    CHECK(test, day_holds("This shift overlaps another one of yours."));
    CHECK(test, day_mine("2027-01-15", 21, "{\"night\":\"2027-01-15\"}"));
    CHECK(test, !day_holds("This shift overlaps another one of yours."));
}

static void t_everybody_gets_their_own_shifts_and_no_pay(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_shifts_mine, .now_utc = day_utc("2027-01-15", 21), .person = DAY_BORIS};
    uint64_t mark = DAY_MARK;
    char bytes[sizeof mark + 1] = {0};
    day_begin();
    CHECK(test, day_collect(ask, "{\"days\":31}"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 1);
    CHECK(test, day_holds("Door"));
    memcpy(bytes, &mark, 3);
    CHECK(test, !day_holds(bytes));
    ask.person = 0;
    CHECK(test, !day_collect(ask, "{\"days\":31}"));
}

static void t_the_coming_nights_have_a_limit_and_a_beginning(ctest_t *test) {
    day_begin();
    CHECK(test, day_upcoming("2027-01-15", 21, "{\"limit\":2}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_upcoming_table), 2);
    CHECK(test, day_holds("Lantern Night"));
    CHECK(test, day_upcoming("2027-01-15", 21, "{\"limit\":2,\"later\":1}"));
    CHECK(test, !day_holds("Lantern Night"));
    CHECK(test, day_holds("Quiet Garden"));
    CHECK(test, day_upcoming("2027-01-15", 21, "{\"later\":0}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_upcoming_table), 1);
    CHECK(test, day_collect((face_day_ask){.look = &club_look_calendar_upcoming, .now_utc = day_utc("2027-01-15", 21), .rows = 1}, "{\"limit\":50}"));
    CHECK_EQ_U64(test, day_rows(&calendar_view_upcoming_table), 1);
}

static void t_a_list_goes_on_after_a_row_and_says_when_it_is_gone(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_calendar_upcoming, .now_utc = day_utc("2027-01-15", 21),
                        .after = core_str_from_cstr(day_first_id)};
    day_begin();
    CHECK(test, day_collect(ask, NULL));
    CHECK(test, !day_answer.gone);
    CHECK_EQ_U64(test, day_answer.before, 1);
    CHECK(test, !day_holds("Lantern Night"));
    memset(&day_calendar.events[NIGHT_TODAY], 0, sizeof day_calendar.events[NIGHT_TODAY]);
    CHECK(test, day_collect(ask, NULL));
    CHECK(test, day_answer.gone);
    CHECK_EQ_U64(test, day_answer.before, 0);
    CHECK(test, day_holds("Velvet Hour"));
    ask.look = &club_look_shifts_mine;
    ask.person = DAY_ANNA;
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
        day_begin();
        if (index < 4) day_without = names[state];
        if (index >= 4) day_states[state].bytes--;
        CHECK(test, day_night("{\"date\":\"2027-01-16\"}") != night[state]);
        CHECK(test, day_mine("2027-01-15", 21, "{\"days\":14}") != mine[state]);
        CHECK(test, day_upcoming("2027-01-15", 21, NULL) != upcoming[state]);
        CHECK_EQ_U64(test, day_other_size, 0);
    }
}

static void t_an_event_that_goes_is_gone_in_both_reads(ctest_t *test) {
    day_begin();
    CHECK(test, day_night("{\"date\":\"2027-01-15\"}") && day_holds("Lantern Night"));
    memset(&day_calendar.events[NIGHT_TODAY], 0, sizeof day_calendar.events[NIGHT_TODAY]);
    CHECK(test, day_night("{\"date\":\"2027-01-15\"}") && !day_holds("Lantern Night"));
    CHECK(test, day_mine("2027-01-15", 21, "{\"night\":\"2027-01-15\"}"));
    CHECK_EQ_U64(test, day_rows(&view_shifts_mine_table), 0);
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":14}"));
    CHECK(test, day_holds("This event is no longer in the calendar."));
}

static void t_wrong_arguments_are_refused(ctest_t *test) {
    static const char *const nights[] = {"{}", "{\"date\":\"2027-02-30\"}", "{\"date\":20468}", "{\"date\":\"\"}", "{\"date\":\"1970-01-01\"}",
                                         "{\"date\":\"tonight\"}"};
    static const char *const mine[] = {"{\"days\":0}", "{\"days\":63}", "{\"days\":-1}", "{\"days\":\"7\"}", "{\"days\":4294967297}",
                                       "{\"night\":\"1970-01-01\"}", "{\"night\":7}", "{\"night\":\"2027-01-15\",\"days\":7}"};
    static const char *const coming[] = {"{\"limit\":0}", "{\"limit\":51}", "{\"limit\":\"5\"}", "{\"later\":2}", "{\"later\":\"1\"}"};
    day_begin();
    for (uint32_t index = 0; index < sizeof nights / sizeof *nights; index++) CHECK(test, !day_night(nights[index]));
    for (uint32_t index = 0; index < sizeof mine / sizeof *mine; index++) CHECK(test, !day_mine("2027-01-15", 21, mine[index]));
    for (uint32_t index = 0; index < sizeof coming / sizeof *coming; index++) CHECK(test, !day_upcoming("2027-01-15", 21, coming[index]));
    CHECK_EQ_U64(test, day_answer.bytes, 0);
    CHECK_EQ_U64(test, day_answer.before, 0);
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":62}"));
}

static void t_what_is_not_asked_right_is_not_read(ctest_t *test) {
    face_look other = club_look_shifts_mine;
    face_day_from from = {.context = day_states, .state = day_state_of, .scratch = &day_scratch};
    face_day_ask ask = {.look = &club_look_shifts_mine, .now_utc = day_utc("2027-01-15", 21), .person = DAY_ANNA, .rows = 1};
    day_begin();
    CHECK(test, !day_collect((face_day_ask){.look = &other, .person = DAY_ANNA}, NULL));
    CHECK(test, !day_collect((face_day_ask){0}, NULL));
    CHECK(test, !face_collect_day(&from, NULL, &day_answer));
    CHECK(test, !face_collect_day(NULL, &ask, &day_answer));
    CHECK(test, !face_collect_day(&from, &ask, NULL));
    from.scratch = NULL;
    CHECK(test, !face_collect_day(&from, &ask, &day_answer));
    from = (face_day_from){.context = day_states, .scratch = &day_scratch};
    CHECK(test, !face_collect_day(&from, &ask, &day_answer));
    from.state = day_state_of;
    day_answer.capacity = 8;
    CHECK(test, !face_collect_day(&from, &ask, &day_answer));
    CHECK_EQ_U64(test, day_answer.bytes, 0);
}

static void t_a_read_changes_no_state(ctest_t *test) {
    day_begin();
    day_calendar_before = day_calendar;
    day_roster_before = day_roster;
    CHECK(test, day_night("{\"date\":\"2027-01-16\"}"));
    CHECK(test, day_mine("2027-01-15", 21, "{\"days\":31}"));
    CHECK(test, day_upcoming("2027-01-15", 21, NULL));
    CHECK(test, memcmp(&day_calendar, &day_calendar_before, sizeof day_calendar) == 0);
    CHECK(test, memcmp(&day_roster, &day_roster_before, sizeof day_roster) == 0);
}

CTEST_SUITE("face_collect_day", {"the_looks_are_sound", t_the_looks_are_sound},
            {"one_night_has_the_events_of_that_night", t_one_night_has_the_events_of_that_night},
            {"tonight_and_the_next_shifts_ask_different_nights", t_tonight_and_the_next_shifts_ask_different_nights},
            {"a_page_without_tonight_begins_with_tonight", t_a_page_without_tonight_begins_with_tonight},
            {"the_night_changes_at_seven", t_the_night_changes_at_seven},
            {"a_party_that_still_runs_after_seven_comes_without_a_night", t_a_party_that_still_runs_after_seven_comes_without_a_night},
            {"two_shifts_at_one_time_say_so", t_two_shifts_at_one_time_say_so},
            {"everybody_gets_their_own_shifts_and_no_pay", t_everybody_gets_their_own_shifts_and_no_pay},
            {"the_coming_nights_have_a_limit_and_a_beginning", t_the_coming_nights_have_a_limit_and_a_beginning},
            {"a_list_goes_on_after_a_row_and_says_when_it_is_gone", t_a_list_goes_on_after_a_row_and_says_when_it_is_gone},
            {"a_state_that_is_missing_or_of_another_size_is_not_read", t_a_state_that_is_missing_or_of_another_size_is_not_read},
            {"an_event_that_goes_is_gone_in_both_reads", t_an_event_that_goes_is_gone_in_both_reads},
            {"wrong_arguments_are_refused", t_wrong_arguments_are_refused},
            {"what_is_not_asked_right_is_not_read", t_what_is_not_asked_right_is_not_read},
            {"a_read_changes_no_state", t_a_read_changes_no_state})
