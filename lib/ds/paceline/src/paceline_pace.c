#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/paceline/paceline.h"
#include "lib/ds/paceline/src/paceline_internal.h"

enum { APART_PPM = 100000, BACK_PPM = 80000, AHEAD_PPM = 100000, RESERVE_PPM = 50000, OPEN_HOURS = 6 };

paceline_rule paceline_usual(void) {
    return (paceline_rule){
        .goal_ppm = PACELINE_WHOLE_PPM,
        .apart_ppm = APART_PPM,
        .back_ppm = BACK_PPM,
        .ahead_ppm = AHEAD_PPM,
        .reserve_ppm = RESERVE_PPM,
        .apart_us = PACELINE_HOUR_US,
        .open_us = OPEN_HOURS * PACELINE_HOUR_US,
        .fresh_us = PACELINE_HOUR_US,
    };
}

uint64_t paceline_passed(int64_t from_us, int64_t until_us) {
    return until_us > from_us ? (uint64_t)until_us - (uint64_t)from_us : 0;
}

uint64_t paceline_goal(const paceline_rule *rule) {
    return rule->goal_ppm < PACELINE_WHOLE_PPM ? rule->goal_ppm : PACELINE_WHOLE_PPM;
}

bool paceline_has_period(const paceline_reading *reading, int64_t now_us) {
    return reading->reset_known && reading->reset_us > now_us && reading->length_us <= PACELINE_LENGTH_MOST_US;
}

bool paceline_is_fresh(const paceline_rule *rule, const paceline_reading *reading, int64_t now_us) {
    if (!reading->used_known || !paceline_has_period(reading, now_us)) return false;
    if (reading->sampled_us > now_us || paceline_passed(reading->sampled_us, now_us) > rule->fresh_us) return false;
    return paceline_passed(reading->sampled_us, reading->reset_us) <= reading->length_us;
}

paceline_forecast paceline_forecast_of(const paceline_rule *rule, const paceline_reading *reading, int64_t now_us) {
    paceline_forecast forecast = {0, false};
    uint64_t left_us = paceline_passed(reading->sampled_us, reading->reset_us);
    if (!reading->pace_known || !paceline_is_fresh(rule, reading, now_us)) return forecast;
    forecast.known = true;
    forecast.at_reset_ppm = UINT64_MAX;
    if (reading->pace_ppm_per_hour <= UINT64_MAX / left_us) {
        forecast.at_reset_ppm = reading->used_ppm + reading->pace_ppm_per_hour * left_us / PACELINE_HOUR_US;
    }
    return forecast;
}

static paceline_pace side_of(uint64_t forecast_ppm, uint64_t goal_ppm, uint32_t points_ppm) {
    if (forecast_ppm > goal_ppm + points_ppm) return PACELINE_FAST;
    return goal_ppm > points_ppm && forecast_ppm < goal_ppm - points_ppm ? PACELINE_SLOW : PACELINE_FITS;
}

void paceline_note(const paceline_rule *rule, paceline_state *state, const paceline_reading *reading, int64_t now_us) {
    paceline_forecast forecast = paceline_forecast_of(rule, reading, now_us);
    paceline_pace side = side_of(forecast.at_reset_ppm, paceline_goal(rule), rule->apart_ppm);
    if (!forecast.known || paceline_passed(state->sampled_us, reading->sampled_us) > rule->fresh_us) *state = (paceline_state){0};
    if (!forecast.known) return;
    if (side != state->side) state->since_us = now_us;
    if (side_of(forecast.at_reset_ppm, paceline_goal(rule), rule->back_ppm) != state->pace) state->pace = PACELINE_FITS;
    if (side != PACELINE_FITS && paceline_passed(state->since_us, now_us) > rule->apart_us) state->pace = side;
    state->side = side;
    state->sampled_us = reading->sampled_us;
}

paceline_pace paceline_follow(const paceline_rule *rule, paceline_state *state, const paceline_reading *reading, int64_t now_us) {
    paceline_note(rule, state, reading, now_us);
    return state->pace;
}
