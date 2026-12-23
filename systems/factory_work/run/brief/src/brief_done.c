#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/brief/src/brief_text.h"

static const char done_heading[] = "## Done when";
static const char *const done_lines[] = {"Done when:", "**Done when**", "**Done when:**", "**Done when**:"};
static const char done_item[] = "- [ ] ";
static const char done_plain[] = "- ";
static const char done_newline[] = "\n";

static bool same_line(const char *line, size_t len, const char *word) {
    size_t kept = brief_trimmed(line, len);
    return kept == strlen(word) && memcmp(line, word, kept) == 0;
}

static bool list_line(const char *line, size_t len) {
    for (size_t index = 0; index < sizeof done_lines / sizeof done_lines[0]; index++) {
        if (same_line(line, len, done_lines[index])) return true;
    }
    return false;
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

static size_t list_end(const char *body, size_t from, size_t len) {
    size_t limit = section_end(body, from, len);
    size_t spot = from;
    bool listed = false;
    while (spot < limit) {
        size_t stop = brief_line_stop(body + spot, limit - spot);
        bool blank = brief_trimmed(body + spot, stop) == 0u;
        if (blank && listed) return spot;
        listed = listed || !blank;
        spot += stop + 1u;
    }
    return limit;
}

bool brief_done_find(const char *body, size_t len, brief_done *done) {
    size_t spot = 0;
    if (body == NULL || done == NULL) return false;
    while (spot < len) {
        size_t stop = brief_line_stop(body + spot, len - spot);
        size_t next = spot + stop + 1u;
        bool heading = same_line(body + spot, stop, done_heading);
        if (heading || list_line(body + spot, stop)) {
            done->first = next < len ? next : len;
            done->end = heading ? section_end(body, done->first, len) : list_end(body, done->first, len);
            return true;
        }
        spot = next;
    }
    return false;
}

static bool starts_with(const char *line, size_t len, const char *word) {
    return len > strlen(word) && memcmp(line, word, strlen(word)) == 0;
}

static size_t item_mark(const char *line, size_t len) {
    if (starts_with(line, len, done_item)) return sizeof done_item - 1u;
    if (!starts_with(line, len, done_plain) || line[sizeof done_plain - 1u] == '[') return 0;
    return sizeof done_plain - 1u;
}

static bool put_item(brief_writer *writer, const char *line, size_t len) {
    size_t kept = brief_trimmed(line, len);
    size_t mark = item_mark(line, kept);
    if (mark == 0u) return false;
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
