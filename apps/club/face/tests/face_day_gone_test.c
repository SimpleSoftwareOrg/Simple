#include <stdio.h>
#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { GONE_PLACES = 4, GONE_WORDS_BYTES = 96 };

typedef struct gone_place {
    const char *block;
    bool tonight_drawn;
    uint8_t reserved[7];
    const char *words;
} gone_place;

static const char gone_words[] = "no longer in the calendar.";
static const char gone_undated[] = "You have a shift whose event is no longer in the calendar. Its day is not known here. Ask who plans the shifts.";
static const char gone_tonight[] = "You have a shift on this night, but its event is no longer in the calendar.";
static const char gone_running[] = "You have a shift that still runs, but its event is no longer in the calendar.";
static const char gone_row[] = "This event is no longer in the calendar. Ask who plans the shifts.";

static const gone_place gone_places[GONE_PLACES] = {
    {.block = "tonight", .words = gone_tonight}, {.block = "night_plan", .words = gone_tonight},
    {.block = "my_shifts", .words = gone_row}, {.block = "my_shifts", .tonight_drawn = true, .words = gone_row}};

static face_day_kit *gone_kit(const gone_place *place, const char *day, int32_t hour) {
    face_day_kit *kit = face_day_kit_begin(place->block);
    kit->tonight_drawn = place->tonight_drawn;
    kit->ask.now_utc = face_day_stage_utc(day, hour);
    return kit;
}

static uint32_t gone_rows(const char *day, const char *time) {
    char words[GONE_WORDS_BYTES];
    (void)snprintf(words, sizeof words, "\"day_words\":\"%s\",\"time_words\":\"%s\"", day, time);
    return face_day_kit_count(words);
}

static void t_an_event_removed_before_it_began_swallows_no_shift(ctest_t *test) {
    for (uint32_t index = 0; index < GONE_PLACES; index++) {
        face_day_kit *kit = gone_kit(&gone_places[index], "2027-01-15", 21);
        const venue_calendar_entry kept = kit->stage->calendar.events[STAGE_TODAY];
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_words));
        face_day_stage_remove(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(gone_places[index].words), 1);
        CHECK_EQ_U64(test, gone_rows("Tonight, Fri 15 Jan", "no times"), index / 2);
        CHECK(test, !face_day_kit_says("Lantern Night") && !face_day_kit_says("Its day is not known"));
        kit->stage->calendar.events[STAGE_TODAY] = kept;
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_words));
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
            CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_words) && !face_day_kit_says("(no date)"));
        }
    }
}

static void t_a_removed_event_of_another_night_stands_on_its_own_day(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    face_day_stage_remove(STAGE_TOMORROW);
    face_day_stage_remove(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_count(gone_row) == 2 && gone_rows("Tomorrow, Sat 16 Jan", "no times") == 1);
    const char *first = strstr(face_day_kit_lines(), "\"day_words\":\"Tomorrow, Sat 16 Jan\",\"time_words\":\"no times\"");
    CHECK(test, first != NULL && strstr(first, "\"day_words\":\"Fri 22 Jan\",\"time_words\":\"no times\"") != NULL);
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
        CHECK_EQ_U64(test, face_day_kit_count("(no date)"), index == 0 ? 0 : 1);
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
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(gone_words));
        face_day_stage_remove(STAGE_TODAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(gone_places[index].words), 1);
        CHECK_EQ_U64(test, gone_rows("Tonight, Fri 15 Jan", "22:00 to 04:00"), index / 2);
    }
}

static void t_a_shift_running_after_seven_outlives_its_event(ctest_t *test) {
    static const gone_place places[] = {{.block = "tonight", .words = gone_running},
                                        {.block = "my_shifts", .words = "Still running, until 09:00"},
                                        {.block = "my_shifts", .tonight_drawn = true, .words = "Still running, until 09:00"}};
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        face_day_kit *kit = gone_kit(&places[index], "2027-01-15", 8);
        face_day_stage_start(STAGE_YESTERDAY);
        face_day_stage_remove(STAGE_YESTERDAY);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(places[index].words), 1);
        CHECK_EQ_U64(test, face_day_kit_count(gone_words), 1);
        CHECK_EQ_U64(test, face_day_kit_count(gone_row), index == 0 ? 0 : 1);
        kit->ask.now_utc = face_day_stage_utc("2027-01-15", 9);
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("no longer in the calendar"));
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
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("no longer in the calendar"));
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
