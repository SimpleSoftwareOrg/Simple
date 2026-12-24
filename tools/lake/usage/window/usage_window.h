#ifndef TOOLS_LAKE_USAGE_WINDOW_USAGE_WINDOW_H
#define TOOLS_LAKE_USAGE_WINDOW_USAGE_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/record/usage_record.h"

enum { USAGE_WINDOW_SAMPLES = 128 };

typedef enum {
    USAGE_EMPTY = 0,
    USAGE_STALE,
    USAGE_NO_RATE,
    USAGE_UNKNOWN_RESET,
    USAGE_LASTS,
    USAGE_MAY_EMPTY,
    USAGE_EMPTIES,
    USAGE_WINDOW_STATES
} usage_window_state;

typedef struct usage_window_time {
    bool known;
    int64_t at_ms;
} usage_window_time;

typedef struct usage_window_sample {
    int64_t time_ms;
    uint32_t used_ppm;
} usage_window_sample;

typedef struct usage_window {
    usage_window_sample samples[USAGE_WINDOW_SAMPLES];
    uint32_t first;
    uint32_t count;
    bool weekly;
    int64_t last_ms;
    int64_t reset_stated_ms;
    usage_window_time reset;
    usage_window_time refusal_reset;
} usage_window;

typedef struct usage_forecast {
    usage_window_state state;
    bool used_known;
    bool reset_inferred;
    bool rate_known;
    uint32_t used_ppm;
    uint64_t rate_ppm_per_hour;
    usage_window_time newest;
    usage_window_time reset;
    usage_window_time early_end;
    usage_window_time late_end;
} usage_forecast;

void usage_window_start(usage_window *window);
bool usage_window_add(usage_window *window, const usage_limit *limit);
usage_forecast usage_window_forecast(const usage_window *window, int64_t now_ms);
bool usage_window_is_weekly(const char *name);
bool usage_window_drops(uint32_t before_ppm, uint32_t after_ppm);

#endif
