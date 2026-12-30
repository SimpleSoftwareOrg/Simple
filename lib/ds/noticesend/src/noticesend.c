#include "lib/ds/noticesend/noticesend.h"

#include <stdbool.h>
#include <stdint.h>

noticesend_habits noticesend_usual(void) {
    static const noticesend_habits usual = {.night_from = 1380, .night_to = 480, .send_at = {480, 780, 1080}, .sounds = true};
    return usual;
}

static bool are_minutes(const noticesend_habits *habits) {
    bool good = habits->night_from < NOTICESEND_DAY_MIN && habits->night_to < NOTICESEND_DAY_MIN;
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) good = good && habits->send_at[index] < NOTICESEND_DAY_MIN;
    return good;
}

static bool is_night(const noticesend_habits *habits, uint32_t minute) {
    bool after_start = minute >= habits->night_from;
    bool before_end = minute < habits->night_to;
    return habits->night_from > habits->night_to ? after_start || before_end : after_start && before_end;
}

static uint64_t apart(uint64_t now_s, uint64_t other_s) {
    return now_s > other_s ? now_s - other_s : other_s - now_s;
}

static uint64_t later(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t earlier(uint64_t first, uint64_t second) {
    return first < second ? first : second;
}

static uint64_t after(uint64_t start_s, uint64_t length_s) {
    return start_s > UINT64_MAX - length_s ? UINT64_MAX : start_s + length_s;
}

static uint64_t count_of(const noticesend_open *open) {
    return (uint64_t)open->told + open->loud + open->again + open->quick + open->calm;
}

static uint64_t next_at(uint32_t local_min, uint32_t minute) {
    uint64_t today = (uint64_t)local_min - local_min % NOTICESEND_DAY_MIN + minute;
    return today > local_min ? today : today + NOTICESEND_DAY_MIN;
}

static uint64_t last_at(uint32_t local_min, uint32_t minute) {
    uint64_t today = (uint64_t)local_min - local_min % NOTICESEND_DAY_MIN + minute;
    if (today <= local_min) return today;
    return today >= NOTICESEND_DAY_MIN ? today - NOTICESEND_DAY_MIN : 0;
}

static uint32_t time_of(const noticesend_habits *habits, uint32_t index) {
    return is_night(habits, habits->send_at[index]) ? habits->night_to : habits->send_at[index];
}

static uint64_t next_time(const noticesend_habits *habits, uint32_t local_min) {
    uint64_t found = UINT64_MAX;
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) found = earlier(found, next_at(local_min, time_of(habits, index)));
    return found;
}

static uint64_t last_time(const noticesend_habits *habits, uint32_t local_min) {
    uint64_t found = 0;
    for (uint32_t index = 0; index < NOTICESEND_TIMES; index++) found = later(found, last_at(local_min, time_of(habits, index)));
    return found;
}

static bool sounds_again(const noticesend_habits *habits, const noticesend_open *open) {
    return habits->sounds && open->again != 0;
}

static noticesend_answer night_wait(const noticesend_habits *habits, const noticesend_open *open, uint32_t local_min) {
    bool waiting = open->loud != 0 || open->quick != 0 || open->calm != 0 || sounds_again(habits, open);
    return (noticesend_answer){.move = NOTICESEND_WAIT, .until_local_min = waiting ? next_at(local_min, habits->night_to) : 0};
}

static bool loud_due(const noticesend_habits *habits, const noticesend_open *open, const noticesend_before *before, uint64_t now_s) {
    bool silent_since = apart(now_s, later(open->again_s, before->sound_s)) >= NOTICESEND_AGAIN_S;
    return open->loud != 0 || (sounds_again(habits, open) && silent_since);
}

static noticesend_answer loud_message(const noticesend_habits *habits, const noticesend_open *open, const noticesend_before *before,
                                      uint64_t now_s) {
    bool full = apart(now_s, before->sound_before_s) < NOTICESEND_SOUNDS_S;
    bool joined = full && apart(now_s, before->sound_s) < NOTICESEND_JOIN_SOUND_S;
    bool sound = habits->sounds && !joined;
    return (noticesend_answer){.count = count_of(open), .move = NOTICESEND_SEND, .sound = sound, .too_many = sound && full};
}

static bool silent_due(const noticesend_habits *habits, const noticesend_open *open, const noticesend_before *before,
                       const noticesend_clock *clock) {
    bool quick = open->quick != 0 && apart(clock->now_s, before->message_s) >= NOTICESEND_JOIN_SILENT_S;
    bool calm = open->calm != 0 && last_time(habits, clock->local_min) > open->calm_local_min;
    return quick || calm;
}

static noticesend_answer day_wait(const noticesend_habits *habits, const noticesend_open *open, const noticesend_before *before,
                                  uint32_t local_min) {
    uint64_t again_s = after(later(open->again_s, before->sound_s), NOTICESEND_AGAIN_S);
    uint64_t quick_s = after(before->message_s, NOTICESEND_JOIN_SILENT_S);
    noticesend_answer answer = {.move = NOTICESEND_WAIT};
    if (sounds_again(habits, open)) answer.until_s = again_s;
    if (open->quick != 0) answer.until_s = answer.until_s != 0 ? earlier(again_s, quick_s) : quick_s;
    if (open->calm != 0) answer.until_local_min = next_time(habits, local_min);
    return answer;
}

noticesend_answer noticesend_next(const noticesend_habits *habits, const noticesend_open *open, const noticesend_before *before,
                                  const noticesend_clock *clock) {
    uint32_t minute = clock->local_min % NOTICESEND_DAY_MIN;
    if (!are_minutes(habits)) return (noticesend_answer){.move = NOTICESEND_REFUSED};
    if (is_night(habits, minute)) return night_wait(habits, open, clock->local_min);
    if (loud_due(habits, open, before, clock->now_s)) return loud_message(habits, open, before, clock->now_s);
    if (silent_due(habits, open, before, clock)) return (noticesend_answer){.count = count_of(open), .move = NOTICESEND_SEND};
    return day_wait(habits, open, before, clock->local_min);
}
