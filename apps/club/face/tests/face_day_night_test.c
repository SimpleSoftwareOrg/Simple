#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

static bool test_says_one_of(const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (face_day_kit_says(words[index])) return true;
    }
    return false;
}

static void t_tonight_shows_the_event_and_the_own_shift(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin("tonight");
        kit->ask.wide = face_day_kit_widths[index];
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count("Lantern Night"), 1);
        CHECK(test, face_day_kit_says("You: Bar, 22:00 to 04:00."));
        CHECK(test, face_day_kit_says("\"to\":\"/night/2027-01-15\""));
        CHECK(test, !face_day_kit_says("Velvet Hour"));
        CHECK(test, !face_day_kit_says("Still running"));
    }
}

static void t_a_party_that_still_runs_after_seven_has_its_own_part(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Open until 09:00. One more event tonight."), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Paper Moon"), 1);
    CHECK(test, face_day_kit_says("As of 08:00") && face_day_kit_says("Friday 15 January"));
    CHECK(test, face_day_kit_says("Since Thursday 14 January, 22:00"));
    CHECK(test, face_day_kit_says("You: Bar, until 09:00."));
    CHECK(test, face_day_kit_says("Lantern Night"));
}

static void t_a_running_party_that_is_removed_is_not_told(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    face_day_stage_remove(STAGE_YESTERDAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Still running"));
    CHECK(test, !face_day_kit_says("22:00 to 09:00"));
}

static void t_an_event_that_is_over_is_said_and_not_left_out(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-16", 5);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("22:00 to 04:00, over"));
    CHECK(test, face_day_kit_says("Lantern Night"));
}

static void t_a_night_leads_to_the_nights_with_an_event_beside_it(ctest_t *test) {
    static const struct {
        const char *night;
        const char *before;
        const char *after;
    } cases[] = {{"2027-01-15", "Before: Thu 14 Jan", "After: Sat 16 Jan"},
                 {"2027-01-14", NULL, "After: Fri 15 Jan"},
                 {"2027-01-23", "Before: Fri 22 Jan", NULL},
                 {"2027-09-01", NULL, NULL}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        face_day_kit *kit = face_day_kit_begin("night_plan");
        kit->night = core_str_from_cstr(cases[index].night);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, cases[index].before != NULL ? face_day_kit_says(cases[index].before) : !face_day_kit_says("Before: "));
        CHECK(test, cases[index].after != NULL ? face_day_kit_says(cases[index].after) : !face_day_kit_says("After: "));
    }
}

static void t_tonight_has_no_way_to_other_nights(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Before: ") && !face_day_kit_says("After: "));
}

static void t_a_night_without_events_says_so(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan"};
    for (uint32_t index = 0; index < 2 * DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index / DAY_KIT_WIDTHS]);
        kit->ask.wide = face_day_kit_widths[index % DAY_KIT_WIDTHS];
        kit->night = core_str_from_cstr("2027-01-18");
        kit->ask.now_utc = face_day_stage_utc("2027-01-18", 22);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("No event"));
        CHECK(test, face_day_kit_says(index >= DAY_KIT_WIDTHS ? "/night/2027" : "/night/2027-01-22"));
    }
}

static void t_a_night_shows_all_its_events_and_the_own_shifts(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    kit->night = core_str_from_cstr("2027-01-16");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("Velvet Hour") && face_day_kit_says("Quiet Garden"));
    CHECK(test, face_day_kit_says("You work: Bar, 20:00 to 00:00") && face_day_kit_says("You work: Bar, 23:00 to 05:00"));
    CHECK(test, face_day_kit_says("Overlaps Quiet Garden, from 23:00.") && face_day_kit_says("Overlaps Velvet Hour, until 00:00."));
    CHECK(test, !face_day_kit_says("Lantern Night"));
}

static void t_without_the_right_to_the_team_one_sees_only_the_own_shift(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan"};
    static const char *const others[] = {"Door", "Boris", "90125"};
    static const char *const shifts[] = {"You work", "Bar", "shift"};
    for (uint32_t index = 0; index < 2; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index]);
        kit->night = core_str_from_cstr("2027-01-16");
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("You work: Bar, 20:00 to 00:00"));
        CHECK(test, !test_says_one_of(others, 3));
        kit->person = (may_person){.person = STAGE_BORIS + 1, .flags = MAY_IS_ACTIVE};
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("Velvet Hour"));
        CHECK(test, !test_says_one_of(shifts, 3));
    }
}

static void test_check_shift_missing(ctest_t *test, face_day_kit *kit, bool is_tonight) {
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_says("Your own shift could not be read just now."));
    CHECK_EQ_U64(test, face_day_kit_count("Lantern Night"), 1);
    (void)is_tonight;
}

static void t_a_night_that_cannot_be_read_says_so(ctest_t *test) {
    static const char *const states[] = {"venue.calendar", "staff.roster", "venue.people"};
    for (uint32_t index = 0; index < 2 * DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin(index < DAY_KIT_WIDTHS ? "tonight" : "night_plan");
        kit->ask.wide = face_day_kit_widths[index % DAY_KIT_WIDTHS];
        kit->stage->without = states[0];
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("could not be read just now."));
        CHECK(test, !face_day_kit_says("No event") && !face_day_kit_says("Lantern Night"));
        kit->stage->without = states[1 + index % 2];
        test_check_shift_missing(test, kit, index < DAY_KIT_WIDTHS);
    }
}

static void t_a_shift_whose_event_is_removed_is_told_on_its_night(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    face_day_stage_start(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("You work: Bar, 22:00 to 04:00") && !face_day_kit_says("no longer in the calendar"));
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Lantern Night"));
    CHECK(test, face_day_kit_says("No event"));
    CHECK_EQ_U64(test, face_day_kit_count("You have a shift on this night, but its event is no longer in the calendar."), 1);
    kit->night = core_str_from_cstr("2027-01-16");
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("no longer in the calendar"));
}

static void t_line_up_dress_and_prices_stand_under_the_event(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    face_day_stage_texts(STAGE_TODAY, &face_day_stage_plain);
    face_day_stage_sell_out(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Aster and Birch") + face_day_kit_count("Early entry"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("Dress: black") + face_day_kit_count("two bars open"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("Sold out"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("15.00") + face_day_kit_count("30.00"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("Not in the calendar yet") + face_day_kit_count("have not arrived"), 0);
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Aster and Birch") && !face_day_kit_says("Early entry"));
}

static void test_tonight_role(ctest_t *test, uint32_t wide, const may_person *person, const char *shift_line) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.wide = wide;
    kit->person = *person;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Lantern Night"), 1);
    CHECK(test, face_day_kit_says(shift_line));
}

static void t_tonight_shows_for_roles_at_both_widths(ctest_t *test) {
    static const uint32_t widths[2] = {390, 1200};
    static const may_person owner = {.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
    static const may_person with_shift = {.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE};
    static const may_person without_shift = {.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE};
    for (uint32_t index = 0; index < 2u; index++) {
        test_tonight_role(test, widths[index], &owner, "You: Bar, 22:00 to 04:00.");
        test_tonight_role(test, widths[index], &with_shift, "You: Bar, 22:00 to 04:00.");
        test_tonight_role(test, widths[index], &without_shift, "You do not work tonight.");
    }
}

CTEST_SUITE("face_day_night", {"line_up_dress_and_prices_stand_under_the_event", t_line_up_dress_and_prices_stand_under_the_event},
            {"tonight_shows_for_roles_at_both_widths", t_tonight_shows_for_roles_at_both_widths},
            {"tonight_shows_the_event_and_the_own_shift", t_tonight_shows_the_event_and_the_own_shift},
            {"a_party_that_still_runs_after_seven_has_its_own_part", t_a_party_that_still_runs_after_seven_has_its_own_part},
            {"a_running_party_that_is_removed_is_not_told", t_a_running_party_that_is_removed_is_not_told},
            {"an_event_that_is_over_is_said_and_not_left_out", t_an_event_that_is_over_is_said_and_not_left_out},
            {"a_night_without_events_says_so", t_a_night_without_events_says_so},
            {"a_night_leads_to_the_nights_with_an_event_beside_it", t_a_night_leads_to_the_nights_with_an_event_beside_it},
            {"tonight_has_no_way_to_other_nights", t_tonight_has_no_way_to_other_nights},
            {"a_night_shows_all_its_events_and_the_own_shifts", t_a_night_shows_all_its_events_and_the_own_shifts},
            {"without_the_right_to_the_team_one_sees_only_the_own_shift", t_without_the_right_to_the_team_one_sees_only_the_own_shift},
            {"a_night_that_cannot_be_read_says_so", t_a_night_that_cannot_be_read_says_so},
            {"a_shift_whose_event_is_removed_is_told_on_its_night", t_a_shift_whose_event_is_removed_is_told_on_its_night})
