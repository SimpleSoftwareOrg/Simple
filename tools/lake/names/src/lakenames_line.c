#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/names/src/lakenames_line.h"

enum { LAKENAMES_DIGITS = 10 };

static const char decimal_digits[] = "0123456789";

static void put(lakenames_line *line, const char *text, size_t length) {
    if (!line->failed) line->failed = !line->write(line->context, text, length);
}

void lakenames_put_text(lakenames_line *line, const char *text) {
    put(line, text, strlen(text));
}

void lakenames_next_text(lakenames_line *line, const char *text) {
    lakenames_put_text(line, "\t");
    lakenames_put_text(line, text);
}

void lakenames_next_number(lakenames_line *line, uint32_t value) {
    char digits[LAKENAMES_DIGITS];
    size_t begin = sizeof digits;
    uint32_t left = value;
    do {
        begin--;
        digits[begin] = decimal_digits[left % 10u];
        left /= 10u;
    } while (left > 0);
    lakenames_put_text(line, "\t");
    put(line, digits + begin, sizeof digits - begin);
}
