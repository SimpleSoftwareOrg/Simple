#include <string.h>

#include "apps/club/face/face_hours.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { TEST_FAR_NIGHTS = 28, TEST_COMING = 22 };

static const char test_sheet[] = "Some shifts may be missing. The shift sheet is the one that counts.";

static void test_all_said(ctest_t *test, const char *const *said, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_STR(test, face_day_kit_says(said[index]) ? said[index] : "", said[index]);
}

static void test_none_said(ctest_t *test, const char *const *said, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_STR(test, face_day_kit_says(said[index]) ? said[index] : "", "");
}

static void t_the_next_shifts_stand_with_day_time_place_and_event(ctest_t *test) {
    static const char *const said[] = {
        "Glass Harbour", "\"to_night\":\"/night/2027-01-16\"", "\"overlap_title\":\"Quiet Garden\",\"overlap_start_at\":\"2027-01-16T23:00\"",
        "\"overlap_title\":\"Velvet Hour\",\"overlap_start_at\":\"2027-01-16T20:00\",\"overlap_end_at\":\"2027-01-17T00:00\""};
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = face_day_kit_widths[index];
        kit->tonight_drawn = true;
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Velvet Hour\""), 1);
        CHECK(test, face_day_kit_says("\"start_at\":\"2027-01-16T20:00\"") && face_day_kit_says("\"end_at\":\"2027-01-17T00:00\""));
        CHECK(test, !face_day_kit_says("Lantern Night"));
        test_all_said(test, said, sizeof said / sizeof said[0]);
        CHECK_EQ_U64(test, face_day_kit_count(test_sheet), 1);
    }
}

static void t_a_page_without_tonight_shows_the_shift_of_tonight(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Lantern Night"), 1);
    CHECK(test, face_day_kit_says("\"near\":\"tonight\""));
}

static void t_no_shift_is_said_with_the_number_of_days(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = face_day_kit_widths[index];
        memset(kit->stage->roster.event, 0, sizeof kit->stage->roster.event);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("No shift in the next 14 days."));
        CHECK_EQ_U64(test, face_day_kit_count(test_sheet), 1);
        kit->tonight_drawn = true;
        kit->nights = 31;
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("No shift in the next 31 days."));
    }
}

static void t_another_shift_is_only_named_beside_one_tonight(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    kit->tonight_drawn = true;
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) {
        if (event != STAGE_TODAY) memset(&kit->stage->roster.event[event], 0, sizeof kit->stage->roster.event[event]);
    }
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("No other shift in the next 14 days."));
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("No other shift"));
}

static void t_the_button_of_the_shift_sheet_stands_only_with_its_address(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("Open the shift sheet"));
    face_day_kit_all_links(kit);
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Open the shift sheet"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("https://club.example/outside"), 1);
}

static void t_a_cancelled_event_is_said(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    face_day_stage_cancel(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"event_title\":\"Glass Harbour\""));
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"cancelled\""), 1);
    CHECK(test, face_day_kit_says("This event is cancelled."));
    CHECK(test, !face_day_kit_says("\"state\":\"gone\""));
}

static void t_a_shift_of_a_removed_event_is_said_without_a_way(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    face_day_stage_remove(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Glass Harbour"));
    CHECK(test, face_day_kit_says("This event is no longer in the calendar. Ask who plans the shifts."));
    CHECK(test, !face_day_kit_says("/night/2027-01-22"));
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"gone\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"planned\""), 3);
    CHECK_EQ_U64(test, face_day_kit_count("\"to_night\":\"/night/"), 3);
}

static void t_what_cannot_be_read_is_said_and_never_shown_as_nothing(ctest_t *test) {
    static const char *const states[] = {"venue.calendar", "venue.people", "staff.roster"};
    for (uint32_t index = 0; index < 3 * DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = face_day_kit_widths[index % DAY_KIT_WIDTHS];
        kit->stage->without = states[index / DAY_KIT_WIDTHS];
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("Your shifts could not be read just now."));
        CHECK(test, !face_day_kit_says("No shift in"));
        CHECK(test, !face_day_kit_says("Velvet Hour"));
    }
}

static void t_a_night_page_that_is_closed_leaves_words_and_no_link(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    kit->closed_page = "/night/{night}";
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("Velvet Hour"));
    CHECK(test, !face_day_kit_says("/night/2027"));
    CHECK(test, !face_day_kit_says("night:2027"));
}

static void t_who_is_not_known_or_not_active_gets_no_shift(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    kit->person.flags = 0;
    (void)face_day_kit_run(kit);
    CHECK(test, !face_day_kit_says("Velvet Hour"));
    kit->person = (may_person){.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE};
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Velvet Hour"), 1);
    CHECK(test, face_day_kit_says("\"position_name\":\"Door\""));
    CHECK(test, !face_day_kit_says("\"position_name\":\"Bar\""));
    CHECK(test, !face_day_kit_says("Quiet Garden"));
}

static void t_what_the_block_does_not_show_is_not_sent(ctest_t *test) {
    static const char *const never[] = {"90125", "You work:", "\"work_words\"", "\"notes\":\"", "\"day_words\"", "\"position\":", "\"event\":\"0", "Boris"};
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    test_none_said(test, never, sizeof never / sizeof never[0]);
}

static void t_many_nights_fit_on_every_width_and_the_rest_is_counted(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("my_shifts");
        kit->ask.wide = face_day_kit_widths[index];
        kit->nights = 31;
        face_day_stage_nights(TEST_FAR_NIGHTS);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_count("Open Table") >= 14);
        CHECK_EQ_U64(test, face_day_kit_count(test_sheet), 1);
        CHECK(test, face_day_kit_count("Open Table") >= TEST_FAR_NIGHTS || face_day_kit_says("Show 11 more"));
    }
}

static void t_the_coming_nights_stand_with_name_and_day(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("coming");
        kit->ask.wide = face_day_kit_widths[index];
        kit->later = "1";
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("\"night_day\":\"2027-01-16\"") && face_day_kit_says("\"start_at\":\"2027-01-16T20:00\""));
        CHECK(test, face_day_kit_says("\"night_day\":\"2027-01-22\"") && face_day_kit_says("\"start_at\":\"2027-01-22T22:00\""));
        CHECK_EQ_U64(test, face_day_kit_count("Velvet Hour") + face_day_kit_count("Glass Harbour"), 2);
        CHECK_EQ_U64(test, face_day_kit_count("\"to_night\":\"/night/2027-01-22\""), 1);
        CHECK_EQ_U64(test, face_day_kit_count("Lantern Night"), 0);
        CHECK(test, !face_day_kit_says("more event"));
    }
}

static void t_a_party_that_still_runs_stays_until_it_ends(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("Lantern Night") && face_day_kit_says("Paper Moon"));
    kit->later = "1";
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("Velvet Hour") && !face_day_kit_says("Paper Moon"));
    CHECK(test, !face_day_kit_says("\"near\":\"tonight\""));
}

static void t_a_page_without_tonight_has_tonight_as_its_first_night(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("coming");
        kit->ask.wide = face_day_kit_widths[index];
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        const char *first = strstr(face_day_kit_lines(), "\"title_short\":\"Lantern Night\"");
        const char *next = strstr(face_day_kit_lines(), "\"title_short\":\"Velvet Hour\"");
        CHECK(test, first != NULL && next != NULL && first < next);
        CHECK(test, face_day_kit_says("\"near\":\"tonight\"") && face_day_kit_says("\"start_at\":\"2027-01-15T22:00\""));
    }
}

static void t_an_event_of_today_that_ended_is_no_coming_night(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    face_day_stage_move(STAGE_TODAY, "2027-01-15", 12, 8);
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 19);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("Lantern Night"));
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 20);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Lantern Night") && face_day_kit_says("Velvet Hour"));
}

static void t_with_only_tonight_no_page_says_that_nothing_comes(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    for (uint32_t event = STAGE_TOMORROW; event < STAGE_EVENTS; event++) face_day_stage_remove(event);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("Lantern Night") && !face_day_kit_says("No coming event"));
    kit->later = "1";
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("No event after tonight in the calendar.") && !face_day_kit_says("No coming event"));
}

static void t_of_22_events_five_stand_and_the_next_are_one_press_away(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    kit->later = "1";
    face_day_stage_nights(TEST_COMING - (STAGE_EVENTS - STAGE_TOMORROW));
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"night_day\":"), 5);
    CHECK(test, face_day_kit_says("\"Show the next 5 of 17\"") && face_day_kit_says("_next"));
    kit->rows = "40";
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"night_day\":"), TEST_COMING);
    CHECK(test, !face_day_kit_says("more event"));
}

static void t_sold_out_stands_only_when_true(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("\"state\":\"sold_out\""));
    face_day_stage_sell_out(STAGE_TOMORROW);
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"sold_out\""), 1);
}

static void t_no_coming_event_and_a_calendar_that_cannot_be_read_differ(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("coming");
        kit->ask.wide = face_day_kit_widths[index];
        for (uint32_t event = 0; event < STAGE_EVENTS; event++) face_day_stage_remove(event);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("No coming event in the calendar."));
        kit->stage->without = "venue.calendar";
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("The coming nights could not be read just now."));
        CHECK(test, !face_day_kit_says("No coming event"));
    }
}

static void t_the_sentence_of_the_sheet_stands_while_the_plan_is_elsewhere(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count(test_sheet), FACE_PLAN_IS_ELSEWHERE);
}

static void t_the_other_pages_are_the_ones_this_person_gets(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("links");
    face_day_kit_all_links(kit);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Staff app: door and seating"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Keys for posting"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Our website"), 1);
    CHECK(test, !face_day_kit_says("shift sheet"));
    CHECK_EQ_U64(test, face_day_kit_count("https://club.example/outside"), 3);
    kit->link_count = 1;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("Staff app: door and seating"));
    CHECK(test, !face_day_kit_says("Keys for posting"));
    CHECK(test, !face_day_kit_says("Our website"));
}

static void fday_arrow_check_block(ctest_t *test, const char *block, uint32_t width) {
    face_day_kit *kit = face_day_kit_begin(block);
    kit->ask.wide = width;
    if (strcmp(block, "earlier_nights") == 0) kit->ask.now_utc = face_day_stage_utc("2027-01-16", 12);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"name\":\"arrowForward\",\"juiTone\":\"quiet\""), 1);
    CHECK(test, face_day_kit_count("\"to_night\":\"/night/") >= 1);
    CHECK(test, face_day_kit_says("\"align\":\"center\""));
}

static void fday_arrow_check_empty(ctest_t *test, const char *block, uint32_t width) {
    face_day_kit *kit = face_day_kit_begin(block);
    kit->ask.wide = width;
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) face_day_stage_remove(event);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"to_night\":\"/night/"), 0);
}

static void fday_arrow_check_gone_shift(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("my_shifts");
    face_day_stage_remove(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"gone\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"to_night\":\"/night/2027-01-22"), 0);
}

static void t_a_row_that_opens_a_night_has_an_arrow_at_its_right(ctest_t *test) {
    static const char *const blocks[] = {"coming", "next_nights", "earlier_nights"};
    static const uint32_t widths[] = {390, 1280};
    for (uint32_t idx = 0; idx < 3; idx++) {
        for (uint32_t pos = 0; pos < 2; pos++) {
            fday_arrow_check_block(test, blocks[idx], widths[pos]);
            fday_arrow_check_empty(test, blocks[idx], widths[pos]);
        }
    }
    fday_arrow_check_gone_shift(test);
}

static void t_a_night_without_an_end_has_no_empty_line(ctest_t *test) {
    static const char *const blocks[] = {"coming", "next_nights", "earlier_nights"};
    for (uint32_t idx = 0; idx < 3; idx++) {
        face_day_kit *kit = face_day_kit_begin(blocks[idx]);
        face_day_stage_move(STAGE_TOMORROW, "2027-01-16", 22, 0);
        if (strcmp(blocks[idx], "earlier_nights") == 0) kit->ask.now_utc = face_day_stage_utc("2027-01-17", 12);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, !face_day_kit_says("\"start_at\":null"));
        CHECK(test, face_day_kit_says("\"start_at\":\"2027-01-16T22:00\""));
    }
}

CTEST_SUITE("face_day_lists", {"a_shift_of_a_removed_event_is_said_without_a_way", t_a_shift_of_a_removed_event_is_said_without_a_way},
            {"a_row_that_opens_a_night_has_an_arrow_at_its_right", t_a_row_that_opens_a_night_has_an_arrow_at_its_right},
            {"a_night_without_an_end_has_no_empty_line", t_a_night_without_an_end_has_no_empty_line},
            {"a_party_that_still_runs_stays_until_it_ends", t_a_party_that_still_runs_stays_until_it_ends},
            {"a_page_without_tonight_has_tonight_as_its_first_night", t_a_page_without_tonight_has_tonight_as_its_first_night},
            {"an_event_of_today_that_ended_is_no_coming_night", t_an_event_of_today_that_ended_is_no_coming_night},
            {"with_only_tonight_no_page_says_that_nothing_comes", t_with_only_tonight_no_page_says_that_nothing_comes},
            {"the_coming_nights_stand_with_name_and_day", t_the_coming_nights_stand_with_name_and_day},
            {"of_22_events_five_stand_and_the_next_are_one_press_away", t_of_22_events_five_stand_and_the_next_are_one_press_away},
            {"sold_out_stands_only_when_true", t_sold_out_stands_only_when_true},
            {"no_coming_event_and_a_calendar_that_cannot_be_read_differ", t_no_coming_event_and_a_calendar_that_cannot_be_read_differ},
            {"the_sentence_of_the_sheet_stands_while_the_plan_is_elsewhere", t_the_sentence_of_the_sheet_stands_while_the_plan_is_elsewhere},
            {"the_next_shifts_stand_with_day_time_place_and_event", t_the_next_shifts_stand_with_day_time_place_and_event},
            {"a_page_without_tonight_shows_the_shift_of_tonight", t_a_page_without_tonight_shows_the_shift_of_tonight},
            {"no_shift_is_said_with_the_number_of_days", t_no_shift_is_said_with_the_number_of_days},
            {"another_shift_is_only_named_beside_one_tonight", t_another_shift_is_only_named_beside_one_tonight},
            {"the_button_of_the_shift_sheet_stands_only_with_its_address", t_the_button_of_the_shift_sheet_stands_only_with_its_address},
            {"a_cancelled_event_is_said", t_a_cancelled_event_is_said},
            {"what_cannot_be_read_is_said_and_never_shown_as_nothing", t_what_cannot_be_read_is_said_and_never_shown_as_nothing},
            {"a_night_page_that_is_closed_leaves_words_and_no_link", t_a_night_page_that_is_closed_leaves_words_and_no_link},
            {"who_is_not_known_or_not_active_gets_no_shift", t_who_is_not_known_or_not_active_gets_no_shift},
            {"what_the_block_does_not_show_is_not_sent", t_what_the_block_does_not_show_is_not_sent},
            {"many_nights_fit_on_every_width_and_the_rest_is_counted", t_many_nights_fit_on_every_width_and_the_rest_is_counted},
            {"the_other_pages_are_the_ones_this_person_gets", t_the_other_pages_are_the_ones_this_person_gets})
