#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/evnames/src/evnames_line.h"

enum { EVNAMES_DIGITS = 10 };

static const char decimal_digits[] = "0123456789";

static void put(evnames_line *line, const char *text, size_t length) {
    if (!line->failed) line->failed = !line->write(line->context, text, length);
}

void evnames_put_text(evnames_line *line, const char *text) {
    put(line, text, strlen(text));
}

void evnames_next_text(evnames_line *line, const char *text) {
    evnames_put_text(line, "\t");
    evnames_put_text(line, text);
}

void evnames_next_number(evnames_line *line, uint32_t value) {
    char digits[EVNAMES_DIGITS];
    size_t begin = sizeof digits;
    uint32_t left = value;
    do {
        begin--;
        digits[begin] = decimal_digits[left % 10u];
        left /= 10u;
    } while (left > 0);
    evnames_put_text(line, "\t");
    put(line, digits + begin, sizeof digits - begin);
}
