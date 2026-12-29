#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { GONE_PLACES = 4 };

typedef struct gone_place {
    const char *block;
    bool tonight_drawn;
    uint8_t reserved[7];
    const char *words;
    const char *any;
} gone_place;

static const char gone_words[] = "no longer in the calendar.";
static const char gone_undated[] = "You have a shift whose event is no longer in the calendar. Its day is not known here. Ask who plans the shifts.";
static const char gone_tonight[] = "You have a shift on this night, but its event is no longer in the calendar.";
static const char gone_running[] = "You have a shift that still runs, but its event is no longer in the calendar.";
static const char gone_row[] = "\"state\":\"gone\"";
static const char *const gone_no_day[] = {"(no date)", "\"night_day\":null"};

static const gone_place gone_places[GONE_PLACES] = {
    {.block = "tonight", .words = gone_tonight, .any = gone_words}, {.block = "night_plan", .words = gone_tonight, .any = gone_words},
    {.block = "my_shifts", .words = gone_row, .any = gone_row}, {.block = "my_shifts", .tonight_drawn = true, .words = gone_row, .any = gone_row}};

static face_day_kit *gone_kit(const gone_place *place, const char *day, int32_t hour) {
    face_day_kit *kit = face_day_kit_begin(place->block);
    kit->tonight_drawn = place->tonight_drawn;
    kit->ask.now_utc = face_day_stage_utc(day, hour);
    return kit;
}

static bool gone_row_has(const char *row, const char *part) {
    const char *end = strchr(row, '}');
    const char *found = strstr(row, part);
    return end != NULL && found != NULL && found < end;
}

static uint32_t gone_rows(const char *day, const char *start, const char *end) {
    uint32_t count = 0;
    for (const char *state = strstr(face_day_kit_lines(), gone_row); state != NULL; state = strstr(state + 1, gone_row)) {
        const char *row = state;
        while (row > face_day_kit_lines() && *row != '{') row--;
        count += gone_row_has(row, day) && gone_row_has(row, start) && gone_row_has(row, end) ? 1 : 0;
    }
    return count;
}

static void t_an_event_removed_before_it_began_swallows_no_shift(ctest_t *test) {
    for (uint32_t index = 0; index < GONE_PLACES; index++) {
        face_day_kit *kit = gone_kit(&gone_places[index], "2027-01-15", 21);
        const venue_calendar_entry kept = kit->stage->calendar.events[STAGE_TODAY];
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_places[index].any));
        face_day_stage_remove(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(gone_places[index].words), 1);
        CHECK_EQ_U64(test, gone_rows("\"night_day\":\"2027-01-15\"", "\"start_at\":null", "\"end_at\":null"), index / 2);
        CHECK(test, !face_day_kit_says("Lantern Night") && !face_day_kit_says("Its day is not known"));
        kit->stage->calendar.events[STAGE_TODAY] = kept;
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_places[index].any));
    }
}

static void t_a_removed_event_is_told_until_its_night_is_over(ctest_t *test) {
    static const char *const later[] = {"2027-01-16", "2027-01-20", "2027-05-01"};
    for (uint32_t index = 0; index < GONE_PLACES; index++) {
        face_day_kit *kit = gone_kit(&gone_places[index], "2027-01-16", 6);
        face_day_stage_remove(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_says(gone_places[index].words));
        for (uint32_t day = 0; day < sizeof later / sizeof later[0]; day++) {
            kit->ask.now_utc = face_day_stage_utc(later[day], 7);
            CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_places[index].any) && !face_day_kit_says(gone_no_day[index / 2]));
        }
    }
}

static void t_a_removed_event_of_another_night_stands_on_its_own_day(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    face_day_stage_remove(STAGE_TOMORROW);
    face_day_stage_remove(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_count(gone_row) == 2 && gone_rows("\"night_day\":\"2027-01-16\"", "\"start_at\":null", "\"end_at\":null") == 1);
    const char *first = strstr(face_day_kit_lines(), "\"night_day\":\"2027-01-16\"");
    CHECK(test, first != NULL && strstr(first, "\"night_day\":\"2027-01-22\"") != NULL);
    kit->nights = 7;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_count(gone_row) == 1);
}

static void t_tonight_tells_no_removed_event_of_another_night(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    face_day_stage_remove(STAGE_TOMORROW);
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_words));
}

static void t_a_night_nobody_knows_is_said_as_such(ctest_t *test) {
    for (uint32_t index = 0; index < GONE_PLACES; index++) {
        if (index == 1) continue;
        face_day_kit *kit = gone_kit(&gone_places[index], "2027-01-15", 21);
        face_day_stage_remove(STAGE_TODAY);
        face_day_stage_forget_night(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(index == 0 ? gone_undated : gone_row), 1);
        CHECK_EQ_U64(test, face_day_kit_count(gone_no_day[index / 2]), index == 0 ? 0 : 1);
    }
}

static void t_no_page_of_a_night_claims_a_shift_without_a_day(ctest_t *test) {
    static const char *const nights[] = {"2027-01-14", "2027-01-15", "2027-01-16", "2027-03-15"};
    for (uint32_t index = 0; index < sizeof nights / sizeof nights[0]; index++) {
        face_day_kit *kit = face_day_kit_begin("night_plan");
        kit->night = core_str_from_cstr(nights[index]);
        face_day_stage_remove(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_count(gone_tonight) == (index == 1 ? 1 : 0));
        face_day_stage_forget_night(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, !face_day_kit_says(gone_words) && !face_day_kit_says("Its day is not known"));
    }
}

static void t_an_event_removed_while_it_runs_swallows_no_shift(ctest_t *test) {
    for (uint32_t index = 0; index < GONE_PLACES; index++) {
        face_day_kit *kit = gone_kit(&gone_places[index], "2027-01-15", 23);
        face_day_stage_start(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_places[index].any));
        face_day_stage_remove(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(gone_places[index].words), 1);
        CHECK_EQ_U64(test, gone_rows("\"night_day\":\"2027-01-15\"", "\"start_at\":\"2027-01-15T22:00\"", "\"end_at\":\"2027-01-16T04:00\""), index / 2);
    }
}

static void t_a_shift_running_after_seven_outlives_its_event(ctest_t *test) {
    static const gone_place places[] = {{.block = "tonight", .words = gone_running},
                                        {.block = "my_shifts", .words = "\"from_before\":true"},
                                        {.block = "my_shifts", .tonight_drawn = true, .words = "\"from_before\":true"}};
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        face_day_kit *kit = gone_kit(&places[index], "2027-01-15", 8);
        face_day_stage_start(STAGE_YESTERDAY);
        face_day_stage_remove(STAGE_YESTERDAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(places[index].words), 1);
        CHECK_EQ_U64(test, face_day_kit_count(index == 0 ? gone_words : "\"end_at\":\"2027-01-15T09:00\""), 1);
        CHECK_EQ_U64(test, face_day_kit_count(gone_row), index == 0 ? 0 : 1);
        kit->ask.now_utc = face_day_stage_utc("2027-01-15", 9);
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(index == 0 ? gone_words : gone_row));
    }
}

static void t_nobody_is_told_of_the_lost_shift_of_another(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan", "my_shifts"};
    for (uint32_t index = 0; index < sizeof blocks / sizeof blocks[0]; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index]);
        kit->person = (may_person){.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE};
        face_day_stage_start(STAGE_TODAY);
        face_day_stage_remove(STAGE_TODAY);
        face_day_stage_remove(STAGE_IN_A_WEEK);
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(index < 2 ? gone_words : gone_row));
    }
}

CTEST_SUITE("face_day_gone", {"an_event_removed_before_it_began_swallows_no_shift", t_an_event_removed_before_it_began_swallows_no_shift},
            {"a_removed_event_is_told_until_its_night_is_over", t_a_removed_event_is_told_until_its_night_is_over},
            {"a_removed_event_of_another_night_stands_on_its_own_day", t_a_removed_event_of_another_night_stands_on_its_own_day},
            {"tonight_tells_no_removed_event_of_another_night", t_tonight_tells_no_removed_event_of_another_night},
            {"a_night_nobody_knows_is_said_as_such", t_a_night_nobody_knows_is_said_as_such},
            {"no_page_of_a_night_claims_a_shift_without_a_day", t_no_page_of_a_night_claims_a_shift_without_a_day},
            {"an_event_removed_while_it_runs_swallows_no_shift", t_an_event_removed_while_it_runs_swallows_no_shift},
            {"a_shift_running_after_seven_outlives_its_event", t_a_shift_running_after_seven_outlives_its_event},
            {"nobody_is_told_of_the_lost_shift_of_another", t_nobody_is_told_of_the_lost_shift_of_another})
