#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/windows/usage_windows.h"

static const char *const usage_windows_states[USAGE_WINDOW_STATES] = {
    [USAGE_EMPTY] = "empty",
    [USAGE_STALE] = "stale",
    [USAGE_NO_RATE] = "no-rate",
    [USAGE_UNKNOWN_RESET] = "unknown-reset",
    [USAGE_LASTS] = "lasts",
    [USAGE_MAY_EMPTY] = "may-empty",
    [USAGE_EMPTIES] = "empties",
};

void usage_windows_start(usage_windows *windows, int64_t now_ms, usage_windows_write_fn write, void *context) {
    memset(windows, 0, sizeof *windows);
    windows->now_ms = now_ms;
    windows->write = write;
    windows->context = context;
}

static void put_number(core_buf_t *row, bool known, uint64_t value) {
    core_buf_put_char(row, '\t');
    if (known) core_buf_put_u64(row, value);
}

static void put_time(core_buf_t *row, const usage_window_time *time) {
    put_number(row, time->known, (uint64_t)time->at_ms);
}

static void put_forecast(core_buf_t *row, const usage_forecast *forecast) {
    put_number(row, forecast->used_known, forecast->used_ppm);
    put_time(row, &forecast->reset);
    put_number(row, forecast->reset.known, forecast->reset_inferred ? 1u : 0u);
    put_number(row, forecast->rate_known, forecast->rate_ppm_per_hour);
    put_time(row, &forecast->early_end);
    put_time(row, &forecast->late_end);
    core_buf_put_char(row, '\t');
    core_buf_put_str(row, core_str_from_cstr(usage_windows_states[forecast->state]));
    put_time(row, &forecast->newest);
    core_buf_put_char(row, '\n');
}

usage_windows_rc usage_windows_end(usage_windows *windows) {
    usage_forecast forecast;
    char text[USAGE_WINDOWS_ROW_BYTES + 1];
    core_buf_t row;
    if (!windows->open) return USAGE_WINDOWS_OK;
    windows->open = false;
    forecast = usage_window_forecast(&windows->window, windows->now_ms);
    if (!core_buf_init(&row, text, sizeof text)) return USAGE_WINDOWS_OUTPUT;
    core_buf_put_str(&row, core_str_from_cstr(windows->account));
    core_buf_put_char(&row, '\t');
    core_buf_put_str(&row, core_str_from_cstr(windows->name));
    put_forecast(&row, &forecast);
    if (core_buf_overflow(&row)) return USAGE_WINDOWS_OUTPUT;
    return windows->write(windows->context, text, core_buf_len(&row)) ? USAGE_WINDOWS_OK : USAGE_WINDOWS_OUTPUT;
}

static int order_of(const usage_windows *windows) {
    int order = strcmp(windows->limit.account, windows->account);
    return order != 0 ? order : strcmp(windows->limit.window, windows->name);
}

static usage_windows_rc open_next(usage_windows *windows) {
    usage_windows_rc result = usage_windows_end(windows);
    memcpy(windows->account, windows->limit.account, sizeof windows->account);
    memcpy(windows->name, windows->limit.window, sizeof windows->name);
    usage_window_start(&windows->window);
    windows->open = true;
    return result;
}

usage_windows_rc usage_windows_line(usage_windows *windows, core_str_t line) {
    usage_windows_rc result = USAGE_WINDOWS_OK;
    int order;
    if (!usage_limit_read(&windows->limit, line)) return USAGE_WINDOWS_INPUT;
    order = order_of(windows);
    if (order < 0) return USAGE_WINDOWS_INPUT;
    if (order > 0) result = open_next(windows);
    if (result != USAGE_WINDOWS_OK) return result;
    return usage_window_add(&windows->window, &windows->limit) ? USAGE_WINDOWS_OK : USAGE_WINDOWS_INPUT;
}
