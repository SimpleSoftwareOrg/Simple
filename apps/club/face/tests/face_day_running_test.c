#include <stdio.h>
#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { TEST_CLEAN_UP_MINUTES = 120, TEST_SHORT_HOURS = 9, TEST_CHANGES = 2, TEST_MORE_NIGHTS = 9 };

typedef struct test_clock {
    const char *eve;
    const char *day;
    int32_t hours;
    uint8_t reserved[4];
} test_clock;

static const test_clock test_changes[TEST_CHANGES] = {{.eve = "2027-03-27", .day = "2027-03-28", .hours = 10},
                                                      {.eve = "2027-10-30", .day = "2027-10-31", .hours = 12}};
static const char test_still[] = "\"from_before\":true";

static face_day_kit *test_at_eight(const char *block) {
    face_day_kit *kit = face_day_kit_begin(block);
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    return kit;
}

static bool test_before(const char *first, const char *second) {
    const char *one = strstr(face_day_kit_lines(), first);
    const char *other = strstr(face_day_kit_lines(), second);
    return one != NULL && other != NULL && one < other;
}

static void t_a_shift_that_still_runs_is_the_first_of_my_shifts(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = test_at_eight("my_shifts");
        kit->ask.wide = face_day_kit_widths[index];
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(test_still), 1);
        CHECK(test, test_before(test_still, "\"event_title\":\"Lantern Night\""));
        CHECK(test, face_day_kit_says("\"event_title\":\"Paper Moon\""));
        CHECK(test, face_day_kit_says("\"start_at\":\"2027-01-14T22:00\",\"end_at\":\"2027-01-15T09:00\""));
        CHECK(test, face_day_kit_says("\"to_night\":\"/night/2027-01-14\""));
    }
}

static void t_a_shift_is_marked_only_while_it_runs_after_seven(ctest_t *test) {
    face_day_kit *kit = test_at_eight("my_shifts");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 6);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("Paper Moon") && !face_day_kit_says(test_still));
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 7);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says(test_still));
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 9);
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("Paper Moon") && !face_day_kit_says(test_still));
}

static const char test_moon[] = "\"event_title\":\"Paper Moon\"";

static void test_leads(ctest_t *test) {
    CHECK_EQ_U64(test, face_day_kit_count("\"what\":\"event\",\"title\":\"Paper Moon\""), 1);
    CHECK(test, face_day_kit_says("\"end_at\":\"2027-01-15T09:00\"") && face_day_kit_says("\"more_count\":1") && face_day_kit_says("\"begun\":true"));
    CHECK(test, face_day_kit_says("\"my_state\":\"running\",\"my_position\":\"Bar\"") && face_day_kit_says("\"my_end_at\":\"2027-01-15T09:00\""));
}

static bool test_at_nine(const test_clock *change, const char *name) {
    char wanted[64];
    return snprintf(wanted, sizeof wanted, "\"%s\":\"%sT09:00\"", name, change->day) < (int)sizeof wanted && face_day_kit_says(wanted);
}

static void t_a_page_with_tonight_tells_the_running_shift_once(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    face_day_kit_block(kit, "my_shifts");
    kit->tonight_drawn = true;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    test_leads(test);
    CHECK(test, !face_day_kit_says(test_moon));
}

static void t_what_tonight_does_not_tell_stands_in_my_shifts(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    face_day_kit_block(kit, "my_shifts");
    kit->tonight_drawn = true;
    face_day_stage_cancel(STAGE_YESTERDAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(test_moon) && face_day_kit_says(test_still) && face_day_kit_says("\"state\":\"cancelled\""));
    kit = test_at_eight("tonight");
    face_day_kit_block(kit, "my_shifts");
    kit->tonight_drawn = true;
    face_day_stage_move(STAGE_YESTERDAY, "2027-01-14", 22, TEST_SHORT_HOURS);
    face_day_stage_work_until(STAGE_YESTERDAY, TEST_CLEAN_UP_MINUTES);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(test_moon) && !face_day_kit_says("\"what\":\"running\""));
}

static void t_a_sold_out_party_that_still_runs_is_told(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    face_day_stage_sell_out(STAGE_YESTERDAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    test_leads(test);
}

static face_day_kit *test_change(const char *block, const test_clock *change, int32_t hour) {
    face_day_kit *kit = face_day_kit_begin(block);
    face_day_stage_move(STAGE_YESTERDAY, change->eve, 22, change->hours);
    face_day_stage_move(STAGE_TODAY, change->day, 22, 6);
    kit->night = core_str_from_cstr(hour < 7 || hour > 9 ? change->eve : change->day);
    kit->ask.now_utc = face_day_stage_utc(hour > 9 ? change->eve : change->day, hour);
    return kit;
}

static void test_tonight_at(ctest_t *test, const test_clock *change, int32_t hour) {
    uint32_t running = hour == 8 ? 1 : 0;
    face_day_kit *kit = test_change("tonight", change, hour);
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"my_state\":\"running\""), running);
    CHECK_EQ_U64(test, face_day_kit_count("\"my_state\":\"planned\""), 1u - running);
    CHECK(test, face_day_kit_says("\"my_position\":\"Bar\""));
    CHECK(test, test_at_nine(change, "my_end_at"));
    CHECK_EQ_U64(test, face_day_kit_count("\"from_before\":true"), running);
    CHECK_EQ_U64(test, face_day_kit_count("\"more_count\":1"), running);
    CHECK_EQ_U64(test, face_day_kit_count("\"position_name\":\"Bar\""), 1u + running);
}

static void t_tonight_is_right_on_both_nights_of_the_clock_change(ctest_t *test) {
    static const int32_t hours[] = {2, 5, 8, 23};
    for (uint32_t index = 0; index < TEST_CHANGES; index++) {
        for (uint32_t place = 0; place < sizeof hours / sizeof hours[0]; place++) test_tonight_at(test, &test_changes[index], hours[place]);
    }
}

static void test_my_shifts_around_seven(ctest_t *test, const test_clock *change) {
    face_day_kit *kit = test_change("my_shifts", change, 6);
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says(test_still));
    CHECK_EQ_U64(test, face_day_kit_count("T22:00\",\"end_at\":\"2027-"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("T09:00\"") + face_day_kit_count("T04:00\""), 2);
    kit = test_change("my_shifts", change, 7);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, test_before(test_still, "\"event_title\":\"Lantern Night\""));
}

static void t_my_shifts_are_right_on_both_nights_of_the_clock_change(ctest_t *test) {
    for (uint32_t index = 0; index < TEST_CHANGES; index++) {
        test_my_shifts_around_seven(test, &test_changes[index]);
        face_day_kit *kit = test_change("my_shifts", &test_changes[index], 7);
        kit->tonight_drawn = true;
        CHECK(test, face_day_kit_run(kit));
        CHECK_EQ_U64(test, face_day_kit_count("Paper Moon") + face_day_kit_count("Lantern Night"), 0);
        kit = test_change("my_shifts", &test_changes[index], 9);
        CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("Paper Moon"));
        CHECK_EQ_U64(test, face_day_kit_count("Lantern Night"), 1);
    }
}

static const char test_none[] = "\"events_count\":0";

static void t_a_later_night_still_says_that_it_has_no_event(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    face_day_stage_remove(STAGE_TOMORROW);
    face_day_stage_remove(STAGE_TOMORROW_LATE);
    kit->night = core_str_from_cstr("2027-01-16");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says(test_none));
}

static void t_an_event_that_runs_over_two_nights_takes_the_calm_line_away(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    face_day_stage_move(STAGE_YESTERDAY, "2027-01-13", 22, 37);
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"end_at\":\"2027-01-15T11:00\""));
    CHECK(test, face_day_kit_says("\"begun\":true") && face_day_kit_says("\"what\":\"event\"") && face_day_kit_says(test_none));
}

static void t_events_that_are_not_shown_are_told_while_last_night_runs(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    face_day_stage_nights(TEST_MORE_NIGHTS);
    for (uint32_t night = 0; night < TEST_MORE_NIGHTS; night++) face_day_stage_move(STAGE_EVENTS + night, "2027-01-15", 20, 2);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"end_at\":\"2027-01-15T09:00\""));
    CHECK(test, face_day_kit_says("\"left_out_count\":") && !face_day_kit_says("\"left_out_count\":0"));
}

static void t_tonight_says_only_what_comes_next(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"what\":\"next\",\"title\":\"Velvet Hour\""));
    CHECK(test, face_day_kit_says("\"start_at\":\"2027-01-16T20:00\""));
    CHECK(test, face_day_kit_says("\"over_count\":0"));
    CHECK(test, face_day_kit_says("\"cancelled_title\":null"));
    kit->night = core_str_from_cstr("2027-01-17");
    kit->ask.now_utc = face_day_stage_utc("2027-01-17", 22);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"what\":\"next\",\"title\":\"Glass Harbour\""));
    CHECK(test, face_day_kit_says("\"start_at\":\"2027-01-22T22:00\""));
}

static void t_tonight_without_a_next_event_says_it_once(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    for (uint32_t event = STAGE_TODAY; event < STAGE_EVENTS; event++) face_day_stage_remove(event);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"what\":\"none\""));
    CHECK(test, face_day_kit_says("\"next_title\":null"));
}

static void t_the_page_of_an_empty_night_keeps_the_whole_sentence(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says(test_none) && face_day_kit_says("\"next_title\":\"Velvet Hour\""));
}

static void t_a_cancelled_evening_reads_as_before(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    face_day_stage_cancel(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"cancelled_title\":\"Lantern Night\""));
    CHECK(test, face_day_kit_says("\"what\":\"next\",\"title\":\"Velvet Hour\"") && face_day_kit_says("\"start_at\":\"2027-01-16T20:00\""));
}

static void t_nobody_sees_the_running_shift_of_another(ctest_t *test) {
    face_day_kit *kit = test_at_eight("my_shifts");
    kit->person = (may_person){.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE};
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("Paper Moon") && !face_day_kit_says(test_still));
}

static void t_a_closed_page_of_the_nights_takes_the_link_and_not_the_event(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("night/2027-01-14"));
    test_leads(test);
    kit = test_at_eight("tonight");
    kit->closed_page = "/night/{night}";
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    test_leads(test);
    CHECK(test, !face_day_kit_says("/night/2027") && !face_day_kit_says("night:2027"));
}

CTEST_SUITE("face_day_running", {"a_shift_that_still_runs_is_the_first_of_my_shifts", t_a_shift_that_still_runs_is_the_first_of_my_shifts},
            {"a_shift_is_marked_only_while_it_runs_after_seven", t_a_shift_is_marked_only_while_it_runs_after_seven},
            {"a_page_with_tonight_tells_the_running_shift_once", t_a_page_with_tonight_tells_the_running_shift_once},
            {"what_tonight_does_not_tell_stands_in_my_shifts", t_what_tonight_does_not_tell_stands_in_my_shifts},
            {"a_sold_out_party_that_still_runs_is_told", t_a_sold_out_party_that_still_runs_is_told},
            {"tonight_is_right_on_both_nights_of_the_clock_change", t_tonight_is_right_on_both_nights_of_the_clock_change},
            {"my_shifts_are_right_on_both_nights_of_the_clock_change", t_my_shifts_are_right_on_both_nights_of_the_clock_change},
            {"a_later_night_still_says_that_it_has_no_event", t_a_later_night_still_says_that_it_has_no_event},
            {"an_event_that_runs_over_two_nights_takes_the_calm_line_away", t_an_event_that_runs_over_two_nights_takes_the_calm_line_away},
            {"events_that_are_not_shown_are_told_while_last_night_runs", t_events_that_are_not_shown_are_told_while_last_night_runs},
            {"tonight_says_only_what_comes_next", t_tonight_says_only_what_comes_next},
            {"tonight_without_a_next_event_says_it_once", t_tonight_without_a_next_event_says_it_once},
            {"the_page_of_an_empty_night_keeps_the_whole_sentence", t_the_page_of_an_empty_night_keeps_the_whole_sentence},
            {"a_cancelled_evening_reads_as_before", t_a_cancelled_evening_reads_as_before},
            {"a_closed_page_of_the_nights_takes_the_link_and_not_the_event", t_a_closed_page_of_the_nights_takes_the_link_and_not_the_event},
            {"nobody_sees_the_running_shift_of_another", t_nobody_sees_the_running_shift_of_another})
