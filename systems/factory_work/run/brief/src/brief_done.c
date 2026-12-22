#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/brief/src/brief_text.h"

static const char done_heading[] = "## Done when";
static const char done_item[] = "- [ ] ";
static const char done_newline[] = "\n";

static bool same_line(const char *line, size_t len, const char *word) {
    size_t kept = brief_trimmed(line, len);
    return kept == strlen(word) && memcmp(line, word, kept) == 0;
}

static size_t section_end(const char *body, size_t from, size_t len) {
    size_t spot = from;
    while (spot < len) {
        size_t stop = brief_line_stop(body + spot, len - spot);
        if (body[spot] == '#') return spot;
        spot += stop + 1u;
    }
    return len;
}

bool brief_done_find(const char *body, size_t len, brief_done *done) {
    size_t spot = 0;
    if (body == NULL || done == NULL) return false;
    while (spot < len) {
        size_t stop = brief_line_stop(body + spot, len - spot);
        size_t next = spot + stop + 1u;
        if (same_line(body + spot, stop, done_heading)) {
            done->first = next < len ? next : len;
            done->end = section_end(body, done->first, len);
            return true;
        }
        spot = next;
    }
    return false;
}

static bool put_item(brief_writer *writer, const char *line, size_t len) {
    size_t mark = sizeof done_item - 1u;
    size_t kept = brief_trimmed(line, len);
    if (kept <= mark || memcmp(line, done_item, mark) != 0) return false;
    brief_put_text(writer, done_item);
    brief_put_clean(writer, line + mark, kept - mark);
    brief_put_text(writer, done_newline);
    return true;
}

size_t brief_items(brief_writer *writer, const char *body, const brief_done *done) {
    size_t count = 0;
    size_t spot = done->first;
    while (spot < done->end) {
        size_t stop = brief_line_stop(body + spot, done->end - spot);
        if (put_item(writer, body + spot, stop)) count++;
        spot += stop + 1u;
    }
    return count;
}
