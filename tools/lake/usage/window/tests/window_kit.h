#ifndef TOOLS_LAKE_USAGE_WINDOW_TESTS_WINDOW_KIT_H
#define TOOLS_LAKE_USAGE_WINDOW_TESTS_WINDOW_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/window/usage_window.h"

enum { KIT_MINUTE_MS = 60000, KIT_HOUR_MS = 3600000, KIT_DAY_MS = 86400000, KIT_PERCENT = 10000 };

int64_t kit_time(int64_t after_ms);
void kit_begin(const char *window_name);
bool kit_share(int64_t after_ms, uint32_t used_ppm);
bool kit_refusal(int64_t after_ms, int64_t reset_after_ms);
bool kit_anchor(int64_t after_ms, int64_t reset_after_ms);
bool kit_add(const usage_limit *limit);
usage_forecast kit_forecast(int64_t after_ms);
usage_forecast kit_forecast_at(int64_t now_ms);

#endif
