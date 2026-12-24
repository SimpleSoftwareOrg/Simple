#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/paceline/paceline.h"
#include "lib/ds/paceline/src/paceline_internal.h"

static bool is_limited(const paceline_limit *limit, const paceline_reading *reading, int64_t now_us) {
    if (!limit->answered) return false;
    if (limit->reset_known) return limit->reset_us > now_us;
    if (paceline_has_period(reading, now_us)) return paceline_passed(limit->answered_us, reading->reset_us) <= reading->length_us;
    if (reading->reset_known && reading->reset_us <= now_us && limit->answered_us < reading->reset_us) return false;
    return paceline_passed(limit->answered_us, now_us) < reading->length_us;
}

static uint64_t smaller(uint64_t left, uint64_t right) {
    return left < right ? left : right;
}

static uint64_t allowed_ppm(const paceline_rule *rule, const paceline_reading *reading, const paceline_question *question,
                            int64_t now_us) {
    uint64_t goal_ppm = paceline_goal(rule);
    uint64_t left_us = paceline_passed(now_us, reading->reset_us);
    uint64_t line_ppm = goal_ppm * (reading->length_us - left_us) / reading->length_us + rule->ahead_ppm;
    uint64_t kept_ppm = question->begun ? 0 : smaller(rule->reserve_ppm, goal_ppm);
    if (question->word == PACELINE_WORD_RUN || left_us <= rule->open_us) return goal_ppm;
    return smaller(line_ppm, goal_ppm - kept_ppm);
}

static paceline_start brake(const paceline_rule *rule, const paceline_reading *reading, int64_t now_us) {
    paceline_forecast forecast = paceline_forecast_of(rule, reading, now_us);
    if (!forecast.known) return PACELINE_START_UNKNOWN;
    return forecast.at_reset_ppm > paceline_goal(rule) ? PACELINE_START_TOO_FAST : PACELINE_START_NOW;
}

static paceline_start start_of(const paceline_rule *rule, const paceline_reading *reading, const paceline_question *question,
                               int64_t now_us) {
    uint64_t wanted_ppm = (uint64_t)reading->used_ppm + question->reserved_ppm + question->expected_ppm;
    paceline_start start = PACELINE_START_NOW;
    if (question->word == PACELINE_WORD_STOP) return PACELINE_START_STOPPED;
    if (is_limited(&question->limit, reading, now_us)) return PACELINE_START_LIMITED;
    if (!paceline_is_fresh(rule, reading, now_us)) return PACELINE_START_UNKNOWN;
    if (question->word == PACELINE_WORD_SLOW) start = brake(rule, reading, now_us);
    if (start != PACELINE_START_NOW) return start;
    return wanted_ppm <= allowed_ppm(rule, reading, question, now_us) ? PACELINE_START_NOW : PACELINE_START_NO_ROOM;
}

paceline_answer paceline_may_start(const paceline_rule *rule, const paceline_reading *reading, const paceline_question *question,
                                   int64_t now_us) {
    return (paceline_answer){start_of(rule, reading, question, now_us), question->word == PACELINE_WORD_MORE};
}
