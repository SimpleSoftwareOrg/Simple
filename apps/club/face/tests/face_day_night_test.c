#include <stdio.h>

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
        CHECK_EQ_U64(test, face_day_kit_count("\"what\":\"event\",\"title\":\"Lantern Night\""), 1);
        CHECK(test, face_day_kit_says("\"my_position\":\"Bar\"") && face_day_kit_says("\"my_start_at\":\"2027-01-15T22:00\""));
        CHECK(test, face_day_kit_says("\"to_night\":\"/night/2027-01-15\""));
        CHECK(test, !face_day_kit_says("\"title\":\"Velvet Hour\"") && !face_day_kit_says("\"what\":\"running\""));
    }
}

static void t_a_party_that_still_runs_after_seven_has_its_own_part(ctest_t *test) {
    static const char *const said[] = {"\"more_count\":1", "\"from_before\":true", "\"begun\":true", "As of 08:00", "Friday 15 January",
                                       "\"start_at\":\"2027-01-14T22:00\"", "\"my_state\":\"running\"",
                                       "\"my_end_at\":\"2027-01-15T09:00\"", "Lantern Night"};
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"what\":\"event\",\"title\":\"Paper Moon\""), 1);
    for (size_t index = 0; index < sizeof said / sizeof said[0]; index++) CHECK_EQ_STR(test, face_day_kit_says(said[index]) ? said[index] : "", said[index]);
}

static const char *const test_nights[] = {"tonight", "night_plan"};

static void test_check_name(ctest_t *test, const char *block, const char *name, const char *said) {
    face_day_kit *kit = face_day_kit_begin(block);
    face_day_stage_call(STAGE_TODAY, core_str_from_cstr(name));
    CHECK(test, face_day_kit_run(kit) && face_day_kit_bound(kit));
    CHECK_EQ_STR(test, face_day_kit_says(said) ? said : block, said);
    CHECK(test, !face_day_kit_says("\xE2\x80\xAE") && !face_day_kit_says("\xFF"));
}

static void t_a_name_with_hidden_signs_and_broken_letters_is_plain_or_marked(ctest_t *test) {
    for (uint32_t index = 0; index < 2; index++) {
        test_check_name(test, test_nights[index], "Slow\nMu\xE2\x80\xAEsic", "\"title\":\"Slow Music\"");
        test_check_name(test, test_nights[index], "Slow\xFFMusic", "\"title\":\"(cannot be shown)\"");
    }
}

static void t_a_text_with_broken_letters_is_marked(ctest_t *test) {
    static const face_day_texts broken = {.line_up = "Aster", .about = "Slow\xFFmusic", .dress = "black", .ticket = "Early entry"};
    for (uint32_t index = 0; index < 2; index++) {
        face_day_kit *kit = face_day_kit_begin(test_nights[index]);
        face_day_stage_texts(STAGE_TODAY, &broken);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_bound(kit));
        CHECK(test, face_day_kit_says("\"about\":\"(not readable)\"") && !face_day_kit_says("\xFF"));
    }
}

static void t_a_running_party_that_is_removed_is_not_told(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    face_day_stage_remove(STAGE_YESTERDAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("\"what\":\"running\"") && !face_day_kit_says("\"from_before\":true"));
    CHECK(test, !face_day_kit_says("Paper Moon"));
}

static void t_an_event_that_is_over_is_said_and_not_left_out(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    kit->ask.now_utc = face_day_stage_utc("2027-01-16", 5);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"over_count\":1") && face_day_kit_says("\"what\":\"over\""));
    CHECK(test, face_day_kit_says("Lantern Night"));
}

static void t_tonight_has_no_way_to_other_nights(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("_ways") && !face_day_kit_says("Before: ") && !face_day_kit_says("After: "));
}

static void t_a_night_without_events_says_so(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan"};
    for (uint32_t index = 0; index < 2 * DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index / DAY_KIT_WIDTHS]);
        kit->ask.wide = face_day_kit_widths[index % DAY_KIT_WIDTHS];
        kit->night = core_str_from_cstr("2027-01-18");
        kit->ask.now_utc = face_day_stage_utc("2027-01-18", 22);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("\"events_count\":0") && face_day_kit_says("\"events\":[]"));
        CHECK(test, face_day_kit_says("/night/2027") == (index < DAY_KIT_WIDTHS));
    }
}

static void test_check_night_shifts(ctest_t *test) {
    CHECK_EQ_U64(test, face_day_kit_count("\"position_name\":\"Bar\""), 2);
    CHECK(test, face_day_kit_says("\"overlap_title\":\"Quiet Garden\",\"overlap_start_at\":\"2027-01-16T23:00\""));
    CHECK(test, face_day_kit_says("\"overlap_title\":\"Velvet Hour\"") && face_day_kit_says("\"overlap_end_at\":\"2027-01-17T00:00\""));
}

static void t_a_night_shows_all_its_events_and_the_own_shifts(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    kit->night = core_str_from_cstr("2027-01-16");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"title\":\"Velvet Hour\"") && face_day_kit_says("\"title\":\"Quiet Garden\""));
    test_check_night_shifts(test);
    CHECK(test, face_day_kit_says("\"start_at\":\"2027-01-16T20:00\"") && !face_day_kit_says("Lantern Night"));
}

static void test_check_other_person(ctest_t *test, face_day_kit *kit, uint32_t index) {
    static const char *const shifts[] = {"\"position_name\":", "\"my_position\":\"", "Bar"};
    kit->person = (may_person){.person = STAGE_BORIS + 1, .flags = MAY_IS_ACTIVE};
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(index == 0 ? "Velvet Hour" : "Quiet Garden"));
    CHECK(test, !test_says_one_of(shifts, 3));
}

static void t_without_the_right_to_the_team_one_sees_only_the_own_shift(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan"};
    static const char *const others[] = {"Door", "Boris", "90125"};
    for (uint32_t index = 0; index < 2; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index]);
        kit->night = core_str_from_cstr("2027-01-16");
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("\"Bar\"") && face_day_kit_says("\"2027-01-17T00:00\"") && !test_says_one_of(others, 3));
        test_check_other_person(test, kit, index);
    }
}

static uint32_t test_others_out(face_day_kit *kit) {
    shifts_entry *entry = &kit->stage->roster.event[STAGE_TOMORROW];
    uint32_t kept = 0;
    uint32_t before = entry->n_rows;
    for (uint32_t index = 0; index < before; index++) {
        if (entry->row[index].person == STAGE_BORIS) continue;
        entry->row[kept] = entry->row[index];
        kept++;
    }
    entry->n_rows = kept & UINT8_MAX;
    return before - kept;
}

static void t_nobody_can_tell_that_a_colleague_works_or_what_is_paid(ctest_t *test) {
    static const char *const blocks[] = {"tonight", "night_plan"};
    static char seen[PAGEBLOCKS_LINES_BYTES];
    for (uint32_t index = 0; index < 3 * 2; index++) {
        face_day_kit *kit = face_day_kit_begin(blocks[index % 2]);
        kit->night = core_str_from_cstr("2027-01-16");
        kit->ask.now_utc = face_day_stage_utc("2027-01-16", 12);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_says("Quiet Garden"));
        (void)snprintf(seen, sizeof seen, "%s", face_day_kit_lines());
        shifts_entry *entry = &kit->stage->roster.event[STAGE_TOMORROW];
        if (index / 2 == 0) CHECK_EQ_U64(test, test_others_out(kit), 1);
        for (uint32_t row = 0; index / 2 == 1 && row < entry->n_rows; row++) entry->row[row].pay_cents = 1;
        if (index / 2 == 2) face_day_stage_position(STAGE_DOOR, core_str_from_cstr("Cloakroom"));
        CHECK(test, face_day_kit_run(kit));
        CHECK_EQ_STR(test, face_day_kit_lines(), seen);
    }
}

static void test_check_shift_missing(ctest_t *test, face_day_kit *kit, bool is_tonight) {
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_says("\"why\":\"shifts_unread\""));
    CHECK_EQ_U64(test, face_day_kit_count("\"title\":\"Lantern Night\""), is_tonight ? 2 : 1);
}

static void t_a_night_that_cannot_be_read_says_so(ctest_t *test) {
    static const char *const states[] = {"venue.calendar", "staff.roster", "venue.people"};
    for (uint32_t index = 0; index < 2 * DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = face_day_kit_begin(index < DAY_KIT_WIDTHS ? "tonight" : "night_plan");
        kit->ask.wide = face_day_kit_widths[index % DAY_KIT_WIDTHS];
        kit->stage->without = states[0];
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, face_day_kit_says("\"text\":\"The events of this night could not be read just now."));
        CHECK(test, !face_day_kit_says("\"what\":\"none\"") && !face_day_kit_says("Lantern Night"));
        kit->stage->without = states[1 + index % 2];
        test_check_shift_missing(test, kit, index < DAY_KIT_WIDTHS);
    }
}

static void t_a_shift_whose_event_is_removed_is_told_on_its_night(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    face_day_stage_start(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("\"position_name\":\"Bar\"") && !face_day_kit_says("\"why\":\"event_gone\""));
    face_day_stage_remove(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Lantern Night"));
    CHECK(test, face_day_kit_says("\"events_count\":0"));
    CHECK_EQ_U64(test, face_day_kit_count("\"why\":\"event_gone\""), 1);
    kit->night = core_str_from_cstr("2027-01-16");
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("\"why\":\"event_gone"));
}

static void t_line_up_dress_and_prices_stand_under_the_event(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("night_plan");
    face_day_stage_texts(STAGE_TODAY, &face_day_stage_plain);
    face_day_stage_sell_out(STAGE_TODAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Aster and Birch") + face_day_kit_count("Early entry"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("\"dress\":\"black\"") + face_day_kit_count("two bars open"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"sold_out\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"price_cents\":1500") + face_day_kit_count("\"price_cents\":3000"), 2);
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
    CHECK_EQ_U64(test, face_day_kit_count("\"what\":\"event\",\"title\":\"Lantern Night\""), 1);
    CHECK(test, face_day_kit_says(shift_line));
}

static void t_tonight_shows_for_roles_at_both_widths(ctest_t *test) {
    static const uint32_t widths[2] = {390, 1200};
    static const may_person owner = {.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
    static const may_person with_shift = {.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE};
    static const may_person without_shift = {.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE};
    for (uint32_t index = 0; index < 2u; index++) {
        test_tonight_role(test, widths[index], &owner, "\"my_state\":\"planned\",\"my_position\":\"Bar\"");
        test_tonight_role(test, widths[index], &with_shift, "\"my_state\":\"planned\",\"my_position\":\"Bar\"");
        test_tonight_role(test, widths[index], &without_shift, "\"my_state\":\"none\"");
    }
}

static void t_dress_alone_stands_at_the_door(ctest_t *test) {
    static const face_day_texts dress_only = {.line_up = "", .about = "", .dress = "dark coat", .ticket = ""};
    face_day_kit *kit = face_day_kit_begin("night_plan");
    face_day_stage_texts(STAGE_TODAY, &dress_only);
    kit->stage->content.entries[kit->stage->content.n_entries - 1u].has_tickets = 0;
    kit->stage->content.entries[kit->stage->content.n_entries - 1u].tickets_count = 0;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"tickets\":[]") && face_day_kit_says("\"dress\":\"dark coat\""));
    CHECK(test, face_day_kit_says("\"line_up\":null") && face_day_kit_says("\"about\":null"));
}

CTEST_SUITE("face_day_night", {"dress_alone_stands_at_the_door", t_dress_alone_stands_at_the_door},
            {"line_up_dress_and_prices_stand_under_the_event", t_line_up_dress_and_prices_stand_under_the_event},
            {"tonight_shows_for_roles_at_both_widths", t_tonight_shows_for_roles_at_both_widths},
            {"tonight_shows_the_event_and_the_own_shift", t_tonight_shows_the_event_and_the_own_shift},
            {"a_name_with_hidden_signs_and_broken_letters_is_plain_or_marked", t_a_name_with_hidden_signs_and_broken_letters_is_plain_or_marked},
            {"a_text_with_broken_letters_is_marked", t_a_text_with_broken_letters_is_marked},
            {"a_party_that_still_runs_after_seven_has_its_own_part", t_a_party_that_still_runs_after_seven_has_its_own_part},
            {"a_running_party_that_is_removed_is_not_told", t_a_running_party_that_is_removed_is_not_told},
            {"an_event_that_is_over_is_said_and_not_left_out", t_an_event_that_is_over_is_said_and_not_left_out},
            {"a_night_without_events_says_so", t_a_night_without_events_says_so},
            {"tonight_has_no_way_to_other_nights", t_tonight_has_no_way_to_other_nights},
            {"a_night_shows_all_its_events_and_the_own_shifts", t_a_night_shows_all_its_events_and_the_own_shifts},
            {"without_the_right_to_the_team_one_sees_only_the_own_shift", t_without_the_right_to_the_team_one_sees_only_the_own_shift},
            {"nobody_can_tell_that_a_colleague_works_or_what_is_paid", t_nobody_can_tell_that_a_colleague_works_or_what_is_paid},
            {"a_night_that_cannot_be_read_says_so", t_a_night_that_cannot_be_read_says_so},
            {"a_shift_whose_event_is_removed_is_told_on_its_night", t_a_shift_whose_event_is_removed_is_told_on_its_night})
