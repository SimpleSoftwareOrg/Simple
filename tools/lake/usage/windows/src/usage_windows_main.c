#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/usage/windows/usage_windows.h"

enum { USAGE_WINDOWS_EXIT_USAGE = 1, USAGE_WINDOWS_EXIT_INPUT = 2, USAGE_WINDOWS_EXIT_OUTPUT = 6 };

static usage_windows windows_now;
static char windows_line[USAGE_LIMIT_LINE_BYTES + 2];

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

static usage_windows_rc take_line(void) {
    size_t length = strlen(windows_line);
    core_str_t line = {windows_line, length - 1};
    if (length == 0 || windows_line[length - 1] != '\n') return USAGE_WINDOWS_INPUT;
    return usage_windows_line(&windows_now, line);
}

static usage_windows_rc run(uint64_t *number) {
    usage_windows_rc result = USAGE_WINDOWS_OK;
    while (result == USAGE_WINDOWS_OK && fgets(windows_line, sizeof windows_line, stdin) != NULL) {
        ++*number;
        result = take_line();
    }
    if (result != USAGE_WINDOWS_OK) return result;
    if (ferror(stdin) != 0) return USAGE_WINDOWS_INPUT;
    result = usage_windows_end(&windows_now);
    return fflush(stdout) == 0 ? result : USAGE_WINDOWS_OUTPUT;
}

static bool read_now(const char *text, int64_t *now_ms) {
    uint64_t number = 0;
    if (!core_parse_u64(core_str_from_cstr(text), &number) || number > INT64_MAX) return false;
    *now_ms = (int64_t)number;
    return true;
}

int main(int count, char **arguments) {
    int64_t now_ms = 0;
    uint64_t number = 0;
    usage_windows_rc result;
    if (count != 2 || !read_now(arguments[1], &now_ms)) {
        (void)fputs("usage: usage-windows NOW_MS < sorted limit lines\n", stderr);
        return USAGE_WINDOWS_EXIT_USAGE;
    }
    usage_windows_start(&windows_now, now_ms, write_out, NULL);
    result = run(&number);
    if (result == USAGE_WINDOWS_OK) return 0;
    if (result == USAGE_WINDOWS_OUTPUT) {
        (void)fputs("usage-windows: the output cannot be written\n", stderr);
        return USAGE_WINDOWS_EXIT_OUTPUT;
    }
    (void)fprintf(stderr, "usage-windows: line %llu is not valid or not in order\n", (unsigned long long)number);
    return USAGE_WINDOWS_EXIT_INPUT;
}
