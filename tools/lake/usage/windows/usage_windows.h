#ifndef TOOLS_LAKE_USAGE_WINDOWS_USAGE_WINDOWS_H
#define TOOLS_LAKE_USAGE_WINDOWS_USAGE_WINDOWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "tools/lake/usage/record/usage_record.h"
#include "tools/lake/usage/window/usage_window.h"

enum { USAGE_WINDOWS_ROW_BYTES = 226 };

typedef enum { USAGE_WINDOWS_OK = 0, USAGE_WINDOWS_INPUT, USAGE_WINDOWS_OUTPUT } usage_windows_rc;

typedef bool (*usage_windows_write_fn)(void *context, const char *text, size_t length);

typedef struct usage_windows {
    int64_t now_ms;
    usage_windows_write_fn write;
    void *context;
    bool open;
    char account[USAGE_ACCOUNT_BYTES + 1];
    char name[USAGE_TEXT_BYTES + 1];
    usage_limit limit;
    usage_window window;
} usage_windows;

void usage_windows_start(usage_windows *windows, int64_t now_ms, usage_windows_write_fn write, void *context);
usage_windows_rc usage_windows_line(usage_windows *windows, core_str_t line);
usage_windows_rc usage_windows_end(usage_windows *windows);

#endif
