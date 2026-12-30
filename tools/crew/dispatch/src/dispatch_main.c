#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "tools/crew/dispatch/dispatch_count.h"

enum { EXIT_USAGE = 1, EXIT_INPUT = 2, EXIT_OUTPUT = 6, TEXT_BYTES = 8388608 };

static char main_text[TEXT_BYTES];
static dispatch_day main_day;
static dispatch_count main_count;

static bool write_file(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

static bool load(const char *path, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole;
    if (file == NULL) return false;
    *text = (core_str_t){main_text, fread(main_text, 1, sizeof main_text, file)};
    whole = ferror(file) == 0 && text->len < sizeof main_text;
    return fclose(file) == 0 && whole;
}

static bool take(const char *path) {
    core_str_t text;
    uint32_t line;
    if (!load(path, &text)) {
        (void)fprintf(stderr, "dispatch: %s cannot be read or is too large\n", path);
        return false;
    }
    line = dispatch_read(text, &main_day);
    if (line != 0) (void)fprintf(stderr, "dispatch: %s: line %u is refused\n", path, line);
    if (line != 0) return false;
    if (dispatch_add(&main_count, dispatchrule_first_table(), &main_day)) return true;
    (void)fprintf(stderr, "dispatch: %s: this day is not later than the one before\n", path);
    return false;
}

int main(int count, char **arguments) {
    dispatch_out out = {stdout, write_file};
    bool written = true;
    if (count < 2) {
        (void)fputs("usage: dispatch DAY [DAY...]\nDAY is the file of one recorded day, the oldest first\n", stderr);
        return EXIT_USAGE;
    }
    written = dispatch_write_head(&out);
    for (int index = 1; index < count && written; index++) {
        if (!take(arguments[index])) return EXIT_INPUT;
        written = dispatch_write_differences(dispatchrule_first_table(), &main_day, &out);
    }
    if (written && dispatch_write_count(dispatchrule_first_table(), &main_count, &out) && fflush(stdout) == 0) return 0;
    (void)fputs("dispatch: the output cannot be written\n", stderr);
    return EXIT_OUTPUT;
}
