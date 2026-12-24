#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/window/src/usage_window_internal.h"
#include "tools/lake/usage/window/usage_window.h"

enum {
    USAGE_MINUTE_MS = 60000,
    USAGE_HOUR_MS = 60 * USAGE_MINUTE_MS,
    USAGE_STALE_MS = 60 * USAGE_MINUTE_MS,
    USAGE_SPAN_LEAST_MS = 30 * USAGE_MINUTE_MS,
    USAGE_SPAN_MOST_MS = 6 * USAGE_HOUR_MS,
    USAGE_WEEK_MS = 7 * 24 * USAGE_HOUR_MS
};

static int64_t later(int64_t time_ms, uint64_t distance_ms) {
    if (distance_ms > (uint64_t)(INT64_MAX - time_ms)) return INT64_MAX;
    return time_ms + (int64_t)distance_ms;
}

static void put_reset(const usage_window *window, int64_t now_ms, usage_forecast *forecast) {
    int64_t missing;
    if (!window->reset.known) return;
    if (window->reset.at_ms > now_ms) {
        forecast->reset = window->reset;
        return;
    }
    missing = USAGE_WEEK_MS - (now_ms - window->reset.at_ms) % USAGE_WEEK_MS;
    if (!window->weekly || missing > INT64_MAX - now_ms) return;
    forecast->reset.known = true;
    forecast->reset.at_ms = now_ms + missing;
    forecast->reset_inferred = true;
}

static const usage_window_sample *put_newest(const usage_window *window, usage_forecast *forecast) {
    const usage_window_sample *newest;
    if (window->count == 0) return NULL;
    newest = usage_window_sample_at(window, window->count - 1);
    forecast->used_known = true;
    forecast->used_ppm = newest->used_ppm;
    forecast->newest.known = true;
    forecast->newest.at_ms = newest->time_ms;
    return newest;
}

static const usage_window_sample *oldest_near(const usage_window *window, const usage_window_sample *newest) {
    uint32_t index = 0;
    while (newest->time_ms - usage_window_sample_at(window, index)->time_ms > USAGE_SPAN_MOST_MS) index++;
    return usage_window_sample_at(window, index);
}

static void put_ends(const usage_window_sample *oldest, const usage_window_sample *newest, usage_forecast *forecast) {
    uint64_t span = (uint64_t)(newest->time_ms - oldest->time_ms);
    uint64_t rise = newest->used_ppm > oldest->used_ppm ? newest->used_ppm - oldest->used_ppm : 0;
    uint64_t work = (USAGE_WHOLE_PPM - newest->used_ppm) * span;
    forecast->rate_known = true;
    forecast->rate_ppm_per_hour = rise * USAGE_HOUR_MS / span;
    forecast->early_end.known = true;
    forecast->early_end.at_ms = later(newest->time_ms, work / (rise + USAGE_POINT_PPM));
    if (rise <= USAGE_POINT_PPM) return;
    forecast->late_end.known = true;
    forecast->late_end.at_ms = later(newest->time_ms, work / (rise - USAGE_POINT_PPM));
}

static usage_window_state state_of_ends(const usage_forecast *forecast) {
    if (!forecast->reset.known) return USAGE_UNKNOWN_RESET;
    if (forecast->early_end.at_ms >= forecast->reset.at_ms) return USAGE_LASTS;
    if (forecast->late_end.known && forecast->late_end.at_ms < forecast->reset.at_ms) return USAGE_EMPTIES;
    return USAGE_MAY_EMPTY;
}

static bool is_stale(const usage_window_sample *newest, int64_t now_ms) {
    return now_ms > newest->time_ms && now_ms - newest->time_ms > USAGE_STALE_MS;
}

static bool was_reset_since(const usage_window *window, const usage_window_sample *newest, int64_t now_ms) {
    int64_t passed_ms;
    if (!window->reset.known || window->reset.at_ms > now_ms) return false;
    passed_ms = now_ms - window->reset.at_ms;
    if (window->weekly) passed_ms %= USAGE_WEEK_MS;
    return newest->time_ms < now_ms - passed_ms;
}

static usage_window_state put_state(const usage_window *window, int64_t now_ms, usage_forecast *forecast) {
    const usage_window_sample *newest = put_newest(window, forecast);
    const usage_window_sample *oldest;
    if (window->refusal_reset.known && window->refusal_reset.at_ms > now_ms) return USAGE_EMPTY;
    if (newest == NULL) return USAGE_NO_RATE;
    if (is_stale(newest, now_ms) || was_reset_since(window, newest, now_ms)) return USAGE_STALE;
    if (newest->used_ppm >= USAGE_WHOLE_PPM) return USAGE_EMPTY;
    oldest = oldest_near(window, newest);
    if (newest->time_ms - oldest->time_ms < USAGE_SPAN_LEAST_MS) return USAGE_NO_RATE;
    put_ends(oldest, newest, forecast);
    return state_of_ends(forecast);
}

usage_forecast usage_window_forecast(const usage_window *window, int64_t now_ms) {
    usage_forecast forecast;
    if (now_ms < 0) now_ms = 0;
    memset(&forecast, 0, sizeof forecast);
    put_reset(window, now_ms, &forecast);
    forecast.state = put_state(window, now_ms, &forecast);
    return forecast;
}
