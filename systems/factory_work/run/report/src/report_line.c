#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/report/report.h"

enum { LINE_DECIMAL = 10, LINE_DIGITS = 10 };

typedef struct line_writer {
    char *text;
    size_t cap;
    size_t used;
    bool failed;
} line_writer;

static void put_bytes(line_writer *writer, const char *bytes, size_t len) {
    if (writer->failed || len >= writer->cap - writer->used) {
        writer->failed = true;
        return;
    }
    memcpy(writer->text + writer->used, bytes, len);
    writer->used += len;
    writer->text[writer->used] = '\0';
}

static void put_text(line_writer *writer, const char *word) {
    put_bytes(writer, word, strlen(word));
}

static void put_number(line_writer *writer, uint32_t value) {
    static const char digits[] = "0123456789";
    char reversed[LINE_DIGITS];
    uint32_t rest = value;
    size_t count = 0;
    do {
        reversed[count] = digits[rest % LINE_DECIMAL];
        count++;
        rest /= LINE_DECIMAL;
    } while (rest != 0u);
    while (count > 0u) {
        count--;
        put_bytes(writer, &reversed[count], 1u);
    }
}

static void put_counts(line_writer *writer, const report *from) {
    put_text(writer, "agent reports ");
    put_number(writer, from->checks);
    put_text(writer, " checks: ");
    put_number(writer, from->passed);
    put_text(writer, " passed, ");
    put_number(writer, from->failed);
    put_text(writer, " failed; ");
    put_number(writer, from->questions);
    put_text(writer, " open questions");
}

size_t report_line(const report *from, char *text, size_t cap) {
    line_writer writer = {.text = text, .cap = cap};
    if (text == NULL || cap == 0u) return 0u;
    text[0] = '\0';
    if (from == NULL) put_text(&writer, "agent gave no report");
    else put_counts(&writer, from);
    if (writer.failed) text[0] = '\0';
    return writer.failed ? 0u : writer.used;
}
