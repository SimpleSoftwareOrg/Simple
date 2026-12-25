#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/noticesend/noticesend.h"
#include "lib/ds/noticesend/tests/noticesend_kit.h"

enum { DAY = NOTICESEND_KIT_DAY, DAY_MIN = NOTICESEND_DAY_MIN, SENT = 6, COMES = 5, AGAIN_MIN = 15, LONGER = 30, HALF_NIGHT = 200 };

typedef struct sent_row {
    uint32_t after;
    uint64_t count;
    bool sound;
    bool too_many;
} sent_row;

typedef struct sent_list {
    sent_row rows[SENT];
    uint32_t count;
} sent_list;

typedef struct comes_row {
    uint32_t after;
    noticesend_kit_news news;
} comes_row;

typedef struct course {
    comes_row comes[COMES];
    sent_row expected[SENT];
    uint32_t minutes;
    uint32_t jump_from;
    uint32_t jump_to;
} course;

typedef struct walk {
    noticesend_kit_phone phone;
    sent_row expected[SENT];
    uint32_t minutes;
} walk;

typedef struct plain_day {
    bool night[DAY_MIN];
    bool times[DAY_MIN];
} plain_day;

static plain_day g_day;
static walk g_walk;
static sent_list g_sent;

static noticesend_habits no_night_with(uint32_t minute) {
    return (noticesend_habits){.send_at = {minute, minute, minute}, .sounds = true};
}

static void note(sent_list *list, const noticesend_answer *answer, uint32_t after) {
    if (answer->move != NOTICESEND_SEND) return;
    if (list->count < SENT) list->rows[list->count] = (sent_row){after, answer->count, answer->sound, answer->too_many};
    list->count++;
}

static void expect_sent(ctest_t *test, const sent_list *list, const sent_row *expected) {
    uint32_t count = 0;
    while (count < SENT && expected[count].count != 0) count++;
    CHECK_EQ_U64(test, list->count, count);
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, list->rows[index].after, expected[index].after);
        CHECK_EQ_U64(test, list->rows[index].count, expected[index].count);
        CHECK_EQ_U64(test, list->rows[index].sound, expected[index].sound);
        CHECK_EQ_U64(test, list->rows[index].too_many, expected[index].too_many);
    }
}

static void what_comes(noticesend_kit_phone *phone, const course *day, uint32_t after) {
    for (uint32_t index = 0; index < COMES; index++) {
        if (day->comes[index].after == after) noticesend_kit_comes(phone, day->comes[index].news);
    }
}

static void follow(ctest_t *test, noticesend_kit_phone phone, const course *day) {
    sent_list list = {0};
    bool jumps = day->jump_from != 0;
    for (uint32_t after = 0; after <= day->minutes; after++) {
        what_comes(&phone, day, after);
        noticesend_answer answer = noticesend_kit_step(&phone);
        note(&list, &answer, after);
        noticesend_kit_pass(&phone);
        if (jumps && phone.clock.local_min == DAY + day->jump_from) {
            phone.clock.local_min = DAY + day->jump_to;
            jumps = false;
        }
    }
    expect_sent(test, &list, day->expected);
}

static void mark_day(const noticesend_habits *habits) {
    g_day = (plain_day){0};
    for (uint32_t minute = habits->night_from; minute != habits->night_to; minute = (minute + 1) % DAY_MIN) g_day.night[minute] = true;
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) {
        uint32_t minute = habits->send_at[index];
        while (g_day.night[minute]) minute = (minute + 1) % DAY_MIN;
        g_day.times[minute] = true;
    }
}

static uint32_t first_free(uint32_t minute) {
    while (g_day.night[minute % DAY_MIN]) minute++;
    return minute;
}

static uint32_t first_time_after(uint32_t minute) {
    minute++;
    while (!g_day.times[minute % DAY_MIN]) minute++;
    return minute;
}

static void ask_each_minute(noticesend_kit_phone phone) {
    g_sent.count = 0;
    for (uint32_t after = 0; after <= g_walk.minutes; after++) {
        noticesend_answer answer = noticesend_kit_step(&phone);
        note(&g_sent, &answer, after);
        noticesend_kit_pass(&phone);
    }
}

static void ask_when_told(noticesend_kit_phone phone) {
    uint64_t next = 0;
    g_sent.count = 0;
    for (uint32_t after = 0; after <= g_walk.minutes; after++) {
        if (after == next) {
            noticesend_answer answer = noticesend_kit_step(&phone);
            note(&g_sent, &answer, after);
            next += noticesend_kit_pause(&phone, &answer);
        }
        noticesend_kit_pass(&phone);
    }
}

static void check_walk(ctest_t *test, noticesend_kit_news news) {
    noticesend_kit_comes(&g_walk.phone, news);
    ask_each_minute(g_walk.phone);
    expect_sent(test, &g_sent, g_walk.expected);
    ask_when_told(g_walk.phone);
    expect_sent(test, &g_sent, g_walk.expected);
}

static void check_loud(ctest_t *test, const noticesend_habits *habits, uint32_t minute) {
    uint32_t first = first_free(minute) - minute;
    uint32_t again = first_free(minute + first + AGAIN_MIN) - minute;
    g_walk = (walk){.phone = noticesend_kit_at(*habits, minute), .minutes = again + LONGER};
    g_walk.expected[0] = (sent_row){first, 1, true, false};
    g_walk.expected[1] = (sent_row){again, 1, true, false};
    check_walk(test, (noticesend_kit_news){.loud = 1});
}

static void check_silent(ctest_t *test, const noticesend_habits *habits, uint32_t minute, bool quick) {
    uint32_t first = (quick ? first_free(minute) : first_time_after(minute)) - minute;
    noticesend_kit_news news = {.quick = quick ? 1 : 0, .calm = quick ? 0 : 1};
    g_walk = (walk){.phone = noticesend_kit_at(*habits, minute), .minutes = first + LONGER};
    g_walk.expected[0] = (sent_row){first, 1, false, false};
    check_walk(test, news);
}

static void check_day(ctest_t *test, noticesend_habits habits) {
    mark_day(&habits);
    for (uint32_t minute = 0; minute < DAY_MIN; minute++) {
        check_loud(test, &habits, minute);
        check_silent(test, &habits, minute, true);
        check_silent(test, &habits, minute, false);
    }
}

static void t_every_minute_of_a_day_is_as_a_plain_model_says(ctest_t *test) {
    check_day(test, noticesend_usual());
    check_day(test, (noticesend_habits){60, 360, {0, 200, 1439}, true});
    check_day(test, no_night_with(700));
}

static void t_the_hour_that_comes_twice_sends_once(ctest_t *test) {
    static const course day = {
        .comes = {{0, {.calm = 1}}, {115, {.calm = 1}}},
        .expected = {{110, 1, false, false}, {1610, 2, false, false}},
        .minutes = 1700,
        .jump_from = 240,
        .jump_to = 180,
    };
    follow(test, noticesend_kit_at(no_night_with(210), 100), &day);
}

static void t_the_missing_hour_loses_no_message(ctest_t *test) {
    static const course day = {
        .comes = {{0, {.calm = 1}}},
        .expected = {{80, 1, false, false}},
        .minutes = 600,
        .jump_from = 180,
        .jump_to = 240,
    };
    follow(test, noticesend_kit_at(no_night_with(210), 100), &day);
}

static void t_a_night_of_forty_entries_is_one_message(ctest_t *test) {
    static const course day = {
        .comes = {{0, {.calm = 9}}, {HALF_NIGHT, {.loud = 1}}, {300, {.calm = 10}}, {400, {.calm = 20}}},
        .expected = {{520, 40, true, false}},
        .minutes = 530,
    };
    follow(test, noticesend_kit_at(noticesend_usual(), 1400), &day);
}

static void t_a_silent_message_does_not_use_up_the_second_sound(ctest_t *test) {
    static const course day = {
        .comes = {{0, {.loud = 1}}, {5, {.quick = 1}}},
        .expected = {{0, 1, true, false}, {5, 2, false, false}, {15, 2, true, false}},
        .minutes = 120,
    };
    follow(test, noticesend_kit_at(noticesend_usual(), 600), &day);
}

static void t_the_oldest_cause_decides_when_it_sounds_again(ctest_t *test) {
    static const course day = {
        .comes = {{0, {.loud = 1}}, {1, {.loud = 1}}, {2, {.loud = 1}}},
        .expected = {{0, 1, true, false}, {1, 2, true, false}, {2, 3, false, false}, {16, 3, true, true}},
        .minutes = 120,
    };
    follow(test, noticesend_kit_at(noticesend_usual(), 600), &day);
}

CTEST_SUITE("noticesend_day", {"every_minute_of_a_day_is_as_a_plain_model_says", t_every_minute_of_a_day_is_as_a_plain_model_says},
            {"the_hour_that_comes_twice_sends_once", t_the_hour_that_comes_twice_sends_once},
            {"the_missing_hour_loses_no_message", t_the_missing_hour_loses_no_message},
            {"a_night_of_forty_entries_is_one_message", t_a_night_of_forty_entries_is_one_message},
            {"a_silent_message_does_not_use_up_the_second_sound", t_a_silent_message_does_not_use_up_the_second_sound},
            {"the_oldest_cause_decides_when_it_sounds_again", t_the_oldest_cause_decides_when_it_sounds_again})
