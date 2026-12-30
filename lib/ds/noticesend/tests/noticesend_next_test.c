#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/noticesend/noticesend.h"
#include "lib/ds/noticesend/tests/noticesend_kit.h"

enum { NOW = NOTICESEND_KIT_NOW, DAY = NOTICESEND_KIT_DAY, NOON = 720, NEXT_DAY = 1440 };

static const uint64_t g_all_largest = 21474836475;

static noticesend_kit_phone usual_with(uint32_t minute, noticesend_open open) {
    noticesend_kit_phone phone = noticesend_kit_at(noticesend_usual(), minute);
    phone.open = open;
    return phone;
}

static noticesend_habits with_night(uint32_t from, uint32_t end) {
    noticesend_habits habits = noticesend_usual();
    habits.night_from = from;
    habits.night_to = end;
    return habits;
}

static noticesend_answer silent(uint64_t count) {
    return (noticesend_answer){.move = NOTICESEND_SEND, .count = count};
}

static noticesend_answer sound(uint64_t count) {
    return (noticesend_answer){.move = NOTICESEND_SEND, .count = count, .sound = true};
}

static noticesend_answer until_minute(uint64_t minute) {
    return (noticesend_answer){.move = NOTICESEND_WAIT, .until_local_min = DAY + minute};
}

static noticesend_answer until_second(uint64_t second) {
    return (noticesend_answer){.move = NOTICESEND_WAIT, .until_s = second};
}

static void expect(ctest_t *test, const noticesend_kit_phone *phone, noticesend_answer expected) {
    noticesend_answer answer = noticesend_kit_ask(phone);
    CHECK_EQ_U64(test, answer.move, expected.move);
    CHECK_EQ_U64(test, answer.count, expected.count);
    CHECK_EQ_U64(test, answer.sound, expected.sound);
    CHECK_EQ_U64(test, answer.too_many, expected.too_many);
    CHECK_EQ_U64(test, answer.until_s, expected.until_s);
    CHECK_EQ_U64(test, answer.until_local_min, expected.until_local_min);
}

static void expect_at(ctest_t *test, const noticesend_kit_phone *phone, uint32_t minute, noticesend_answer expected) {
    noticesend_kit_phone moved = *phone;
    moved.clock.local_min = DAY + minute;
    expect(test, &moved, expected);
}

static void t_nothing_sounds_at_night(ctest_t *test) {
    noticesend_kit_phone over_midnight = usual_with(0, (noticesend_open){.loud = 1});
    noticesend_kit_phone after_midnight = over_midnight;
    after_midnight.habits = with_night(60, 360);
    expect_at(test, &over_midnight, 1379, sound(1));
    expect_at(test, &over_midnight, 1380, until_minute(NEXT_DAY + 480));
    expect_at(test, &over_midnight, 0, until_minute(480));
    expect_at(test, &over_midnight, 479, until_minute(480));
    expect_at(test, &over_midnight, 480, sound(1));
    expect_at(test, &after_midnight, 59, sound(1));
    expect_at(test, &after_midnight, 60, until_minute(360));
    expect_at(test, &after_midnight, 359, until_minute(360));
    expect_at(test, &after_midnight, 360, sound(1));
}

static void t_each_open_group_waits_for_the_morning(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(120, (noticesend_open){.again = 1, .again_s = NOW - NOTICESEND_AGAIN_S});
    expect(test, &phone, until_minute(480));
    phone.open = (noticesend_open){.quick = 1};
    expect(test, &phone, until_minute(480));
    phone.open = (noticesend_open){.calm = 1, .calm_local_min = DAY};
    expect(test, &phone, until_minute(480));
}

static void t_a_mockup_at_noon_is_sent_at_once_and_silent(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(NOON, (noticesend_open){.quick = 1});
    expect(test, &phone, silent(1));
    expect_at(test, &phone, 120, until_minute(480));
    expect_at(test, &phone, 480, silent(1));
}

static void t_more_mockups_are_joined_for_two_minutes(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(NOON, (noticesend_open){.quick = 2, .told = 1});
    phone.before.message_s = NOW - 119;
    expect(test, &phone, until_second(NOW + 1));
    phone.before.message_s = NOW - 120;
    expect(test, &phone, silent(3));
}

static void t_the_number_did_not_grow_so_nothing_is_sent(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(780, (noticesend_open){.told = 4});
    phone.before.message_s = NOW - 9000;
    expect(test, &phone, until_second(0));
    expect_at(test, &phone, 60, until_second(0));
}

static void t_a_calm_entry_waits_for_the_next_time(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(780, (noticesend_open){.calm = 1, .told = 4, .calm_local_min = DAY + 650});
    expect_at(test, &phone, 700, until_minute(780));
    expect_at(test, &phone, 779, until_minute(780));
    expect(test, &phone, silent(5));
    phone.open.calm_local_min = DAY + 780;
    expect(test, &phone, until_minute(1080));
    phone.open.calm_local_min = DAY + 1081;
    expect_at(test, &phone, 1100, until_minute(NEXT_DAY + 480));
}

static void t_a_sound_goes_out_at_once_and_counts_all(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(600, (noticesend_open){.loud = 1, .told = 2});
    expect(test, &phone, sound(3));
    phone.open = (noticesend_open){.loud = 10000, .told = 1, .again = 10, .quick = 100, .calm = 1000, .again_s = NOW};
    expect(test, &phone, sound(11111));
}

static void t_the_same_cause_sounds_once_more_after_fifteen_minutes(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(600, (noticesend_open){.again = 1, .again_s = NOW - 899});
    phone.before = (noticesend_before){.message_s = NOW - 899, .sound_s = NOW - 899};
    expect(test, &phone, until_second(NOW + 1));
    phone.open.again_s = NOW - 900;
    phone.before = (noticesend_before){.message_s = NOW - 900, .sound_s = NOW - 900};
    expect(test, &phone, sound(1));
    phone.open.again = 2;
    phone.before = (noticesend_before){.message_s = NOW - 10, .sound_s = NOW - 10};
    expect(test, &phone, until_second(NOW + 890));
    phone.open = (noticesend_open){.told = 1};
    phone.before.sound_s = NOW - 900;
    expect(test, &phone, until_second(0));
}

static void t_a_cause_that_joined_without_sound_waits_its_own_fifteen_minutes(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(600, (noticesend_open){.again = 1, .again_s = NOW - 899});
    phone.before = (noticesend_before){.message_s = NOW - 899, .sound_s = NOW - 960};
    expect(test, &phone, until_second(NOW + 1));
    phone.open.again_s = NOW - 900;
    expect(test, &phone, sound(1));
}

static void t_the_earlier_of_two_seconds_is_told(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(600, (noticesend_open){.again = 1, .quick = 1, .calm = 1, .calm_local_min = DAY + 600});
    noticesend_answer expected = until_minute(780);
    phone.open.again_s = NOW - 890;
    phone.before = (noticesend_before){.message_s = NOW - 20, .sound_s = NOW - 890};
    expected.until_s = NOW + 10;
    expect(test, &phone, expected);
    phone.before.message_s = NOW - 115;
    expected.until_s = NOW + 5;
    expect(test, &phone, expected);
}

static void t_a_third_sound_is_told_as_too_many_and_still_sent(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(1000, (noticesend_open){.loud = 1, .told = 2});
    noticesend_answer expected = sound(3);
    phone.before = (noticesend_before){.sound_s = NOW - 600, .sound_before_s = NOW - 43200};
    expect(test, &phone, expected);
    phone.before.sound_before_s = NOW - 43199;
    expected.too_many = true;
    expect(test, &phone, expected);
}

static void t_a_third_cause_joins_a_message_under_ten_minutes_old(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(1000, (noticesend_open){.loud = 1, .told = 2});
    phone.before = (noticesend_before){.sound_s = NOW - 599, .sound_before_s = NOW - 43199};
    expect(test, &phone, silent(3));
    phone.before.sound_before_s = 0;
    expect(test, &phone, sound(3));
}

static void t_with_sounds_off_it_is_sent_once_and_silent(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(600, (noticesend_open){.loud = 1});
    phone.habits.sounds = false;
    expect(test, &phone, silent(1));
    phone.before = (noticesend_before){.sound_s = NOW - 600, .sound_before_s = NOW - 700};
    expect(test, &phone, silent(1));
    phone.open = (noticesend_open){.again = 1, .again_s = 1};
    phone.before = (noticesend_before){0};
    expect(test, &phone, until_second(0));
    expect_at(test, &phone, 60, until_second(0));
}

static void t_a_time_in_the_night_moves_to_its_end(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(540, (noticesend_open){.calm = 1, .calm_local_min = DAY - 100});
    phone.habits = with_night(1380, 540);
    expect_at(test, &phone, 480, until_minute(540));
    expect(test, &phone, silent(1));
    phone.open.calm_local_min = DAY + 500;
    expect(test, &phone, silent(1));
    phone.open.calm_local_min = DAY + 1081;
    expect_at(test, &phone, 1100, until_minute(NEXT_DAY + 540));
}

static void t_equal_ends_are_no_night(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(0, (noticesend_open){.loud = 1});
    phone.habits = with_night(0, 0);
    expect(test, &phone, sound(1));
    phone.habits = with_night(600, 600);
    expect_at(test, &phone, 599, sound(1));
    expect_at(test, &phone, 600, sound(1));
}

static void t_a_clock_set_back_silences_nothing(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(NOON, (noticesend_open){.quick = 1});
    phone.before.message_s = NOW + 500;
    expect(test, &phone, silent(1));
    phone.before.message_s = NOW + 50;
    expect(test, &phone, until_second(NOW + 170));
    phone.open = (noticesend_open){.loud = 1};
    phone.before = (noticesend_before){.sound_s = NOW + 90000, .sound_before_s = NOW + 89000};
    expect(test, &phone, sound(1));
    phone.open = (noticesend_open){.again = 1, .again_s = NOW + 90000};
    expect(test, &phone, sound(1));
    phone.open = (noticesend_open){.calm = 1, .calm_local_min = DAY + NEXT_DAY + 700};
    expect(test, &phone, until_minute(780));
    expect_at(test, &phone, NEXT_DAY + 780, silent(1));
}

static void expect_refused(ctest_t *test, noticesend_habits habits) {
    noticesend_kit_phone phone = usual_with(NOON, (noticesend_open){.loud = 1});
    phone.habits = habits;
    expect(test, &phone, (noticesend_answer){.move = NOTICESEND_REFUSED});
}

static void t_a_minute_outside_the_day_is_refused(ctest_t *test) {
    expect_refused(test, with_night(NOTICESEND_DAY_MIN, 480));
    expect_refused(test, with_night(1380, NOTICESEND_DAY_MIN));
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) {
        noticesend_habits habits = noticesend_usual();
        habits.send_at[index] = NOTICESEND_DAY_MIN;
        expect_refused(test, habits);
    }
}

static void t_the_last_minute_of_the_day_is_allowed(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(NOON, (noticesend_open){.calm = 1, .calm_local_min = DAY + NOON});
    phone.habits = (noticesend_habits){.night_from = 1439, .night_to = 1439, .send_at = {1439, 1439, 1439}};
    expect(test, &phone, until_minute(1439));
}

static void t_the_largest_numbers_do_not_overflow(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(0, (noticesend_open){.calm = 1, .calm_local_min = UINT32_MAX});
    noticesend_answer late = {.move = NOTICESEND_WAIT, .until_local_min = 4294967520};
    phone.clock = (noticesend_clock){.now_s = UINT64_MAX, .local_min = UINT32_MAX};
    expect(test, &phone, late);
    phone = usual_with(600, (noticesend_open){0, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, 0});
    phone.clock.now_s = UINT64_MAX;
    expect(test, &phone, sound(g_all_largest));
    phone.open = (noticesend_open){.quick = 1};
    phone.before.message_s = UINT64_MAX;
    expect(test, &phone, until_second(UINT64_MAX));
}

static void t_the_first_day_of_all_has_no_time_before_it(ctest_t *test) {
    noticesend_kit_phone phone = usual_with(0, (noticesend_open){.calm = 1});
    phone.habits = with_night(0, 0);
    phone.clock.local_min = 10;
    expect(test, &phone, (noticesend_answer){.move = NOTICESEND_WAIT, .until_local_min = 480});
}

CTEST_SUITE("noticesend_next", {"nothing_sounds_at_night", t_nothing_sounds_at_night},
            {"each_open_group_waits_for_the_morning", t_each_open_group_waits_for_the_morning},
            {"a_mockup_at_noon_is_sent_at_once_and_silent", t_a_mockup_at_noon_is_sent_at_once_and_silent},
            {"more_mockups_are_joined_for_two_minutes", t_more_mockups_are_joined_for_two_minutes},
            {"the_number_did_not_grow_so_nothing_is_sent", t_the_number_did_not_grow_so_nothing_is_sent},
            {"a_calm_entry_waits_for_the_next_time", t_a_calm_entry_waits_for_the_next_time},
            {"a_sound_goes_out_at_once_and_counts_all", t_a_sound_goes_out_at_once_and_counts_all},
            {"the_same_cause_sounds_once_more_after_fifteen_minutes", t_the_same_cause_sounds_once_more_after_fifteen_minutes},
            {"a_cause_that_joined_without_sound_waits_its_own_fifteen_minutes",
             t_a_cause_that_joined_without_sound_waits_its_own_fifteen_minutes},
            {"the_earlier_of_two_seconds_is_told", t_the_earlier_of_two_seconds_is_told},
            {"a_third_sound_is_told_as_too_many_and_still_sent", t_a_third_sound_is_told_as_too_many_and_still_sent},
            {"a_third_cause_joins_a_message_under_ten_minutes_old", t_a_third_cause_joins_a_message_under_ten_minutes_old},
            {"with_sounds_off_it_is_sent_once_and_silent", t_with_sounds_off_it_is_sent_once_and_silent},
            {"a_time_in_the_night_moves_to_its_end", t_a_time_in_the_night_moves_to_its_end},
            {"equal_ends_are_no_night", t_equal_ends_are_no_night},
            {"a_clock_set_back_silences_nothing", t_a_clock_set_back_silences_nothing},
            {"a_minute_outside_the_day_is_refused", t_a_minute_outside_the_day_is_refused},
            {"the_last_minute_of_the_day_is_allowed", t_the_last_minute_of_the_day_is_allowed},
            {"the_largest_numbers_do_not_overflow", t_the_largest_numbers_do_not_overflow},
            {"the_first_day_of_all_has_no_time_before_it", t_the_first_day_of_all_has_no_time_before_it})
