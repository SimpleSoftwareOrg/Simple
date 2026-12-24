#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "tools/lake/usage/window/src/usage_window_internal.h"
#include "tools/lake/usage/window/usage_window.h"

void usage_window_start(usage_window *window) {
    memset(window, 0, sizeof *window);
}

const usage_window_sample *usage_window_sample_at(const usage_window *window, uint32_t index) {
    return &window->samples[(window->first + index) % USAGE_WINDOW_SAMPLES];
}

static const usage_window_sample *newest_of(const usage_window *window) {
    return window->count == 0 ? NULL : usage_window_sample_at(window, window->count - 1);
}

bool usage_window_is_weekly(const char *name) {
    static const char word[] = "seven_day";
    size_t length = sizeof word - 1;
    if (strncmp(name, word, length) != 0) return false;
    return name[length] == '\0' || name[length] == '_' || name[length] == ':';
}

static void add_reset(usage_window *window, const usage_limit *limit) {
    if (!limit->reset_known) return;
    if (window->reset.known && limit->time_ms == window->reset_stated_ms) return;
    window->reset.known = true;
    window->reset.at_ms = limit->reset_ms;
    window->reset_stated_ms = limit->time_ms;
}

static void add_refusal(usage_window *window, const usage_limit *limit) {
    const usage_window_sample *newest = newest_of(window);
    if (!limit->reset_known || (newest != NULL && newest->time_ms >= limit->time_ms)) return;
    if (window->refusal_reset.known && window->refusal_reset.at_ms >= limit->reset_ms) return;
    window->refusal_reset.known = true;
    window->refusal_reset.at_ms = limit->reset_ms;
}

bool usage_window_drops(uint32_t before_ppm, uint32_t after_ppm) {
    return before_ppm > after_ppm && before_ppm - after_ppm >= USAGE_POINT_PPM;
}

static void add_sample(usage_window *window, const usage_limit *limit) {
    const usage_window_sample *newest = newest_of(window);
    usage_window_sample *place;
    if (newest != NULL && newest->time_ms == limit->time_ms) return;
    if (newest != NULL && usage_window_drops(newest->used_ppm, limit->used_ppm)) window->count = 0;
    if (window->count == USAGE_WINDOW_SAMPLES) {
        window->first = (window->first + 1) % USAGE_WINDOW_SAMPLES;
        window->count--;
    }
    place = &window->samples[(window->first + window->count) % USAGE_WINDOW_SAMPLES];
    place->time_ms = limit->time_ms;
    place->used_ppm = limit->used_ppm;
    window->count++;
    window->refusal_reset.known = false;
}

bool usage_window_add(usage_window *window, const usage_limit *limit) {
    if (limit->time_ms < window->last_ms) return false;
    window->last_ms = limit->time_ms;
    window->weekly = usage_window_is_weekly(limit->window);
    add_reset(window, limit);
    if (limit->refused) add_refusal(window, limit);
    if (!limit->refused && limit->used_known) add_sample(window, limit);
    return true;
}
