#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/window/tests/window_kit.h"

static const int64_t kit_start_ms = 1700000000000;

static usage_window kit_window;
static usage_limit kit_limit;

int64_t kit_time(int64_t after_ms) {
    return kit_start_ms + after_ms;
}

void kit_begin(const char *window_name) {
    usage_window_start(&kit_window);
    memset(&kit_limit, 0, sizeof kit_limit);
    memcpy(kit_limit.window, window_name, strlen(window_name) + 1);
}

static bool add_at(int64_t after_ms) {
    kit_limit.time_ms = kit_time(after_ms);
    return usage_window_add(&kit_window, &kit_limit);
}

bool kit_share(int64_t after_ms, uint32_t used_ppm) {
    kit_limit.refused = false;
    kit_limit.reset_known = false;
    kit_limit.used_known = true;
    kit_limit.used_ppm = used_ppm;
    return add_at(after_ms);
}

bool kit_refusal(int64_t after_ms, int64_t reset_after_ms) {
    kit_limit.used_ppm = 0;
    kit_limit.refused = true;
    kit_limit.used_known = false;
    kit_limit.reset_known = true;
    kit_limit.reset_ms = kit_time(reset_after_ms);
    return add_at(after_ms);
}

bool kit_anchor(int64_t after_ms, int64_t reset_after_ms) {
    kit_limit.refused = false;
    kit_limit.used_known = false;
    kit_limit.used_ppm = 0;
    kit_limit.reset_known = true;
    kit_limit.reset_ms = kit_time(reset_after_ms);
    return add_at(after_ms);
}

bool kit_add(const usage_limit *limit) {
    return usage_window_add(&kit_window, limit);
}

usage_forecast kit_forecast_at(int64_t now_ms) {
    return usage_window_forecast(&kit_window, now_ms);
}

usage_forecast kit_forecast(int64_t after_ms) {
    return kit_forecast_at(kit_time(after_ms));
}
