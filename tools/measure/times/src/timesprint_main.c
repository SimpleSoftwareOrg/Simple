#include <stdio.h>
#include <string.h>

#include "tools/measure/times/timesprint.h"

enum { MAIN_BYTES = 65536, MAIN_GOOD = 0, MAIN_USAGE = 2, MAIN_INPUT = 3, MAIN_OUTPUT = 4 };

static unsigned char main_bytes[MAIN_BYTES];

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

int main(int count, char **arguments) {
    timesprint print = {.write = write_out};
    bool written;
    size_t got = 0;
    print.taps = count == 2 && strcmp(arguments[1], "--taps") == 0;
    if (count != 1 && !print.taps) {
        (void)fputs("usage: timesprint [--taps] < times-YYYY-MM-DD.rows > times.csv\n", stderr);
        return MAIN_USAGE;
    }
    written = timesprint_head(&print);
    while (written && (got = fread(main_bytes, 1, sizeof main_bytes, stdin)) > 0) written = timesprint_take(&print, main_bytes, got);
    timesprint_end(&print);
    if (!written || fflush(stdout) != 0) return MAIN_OUTPUT;
    if (ferror(stdin) != 0) return MAIN_INPUT;
    (void)fprintf(stderr, "timesprint: %llu rows, %llu of the other kind, %llu bytes skipped\n", (unsigned long long)print.rows,
                  (unsigned long long)print.others, (unsigned long long)print.skipped);
    return MAIN_GOOD;
}
