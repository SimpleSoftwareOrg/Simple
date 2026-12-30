#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/said/said.h"
#include "systems/factory_work/run/hide/hide.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { SENTENCE_SHORT = 40, SENTENCE_FULL = 240, SENTENCE_LIST_MARK = sizeof "- " - 1, SENTENCE_LINK_LEAST = sizeof "[a" - 1 };

typedef struct sentence_span {
    size_t from;
    size_t stop;
} sentence_span;

typedef struct sentence_walk {
    core_str_t message;
    sentence_span first;
    sentence_span second;
    sentence_span quiet;
} sentence_walk;

static bool sentence_is_text(core_str_t line) {
    if (line.len == 0 || line.ptr[0] == '#' || line.ptr[0] == '|') return false;
    return !core_str_starts_with(line, core_str_from_cstr("```"));
}

static core_str_t sentence_bare(core_str_t line) {
    line = core_str_trim(line);
    if (line.len > SENTENCE_LIST_MARK && (line.ptr[0] == '-' || line.ptr[0] == '*' || line.ptr[0] == '>') && line.ptr[1] == ' ') {
        line = core_str_trim((core_str_t){.ptr = line.ptr + SENTENCE_LIST_MARK, .len = line.len - SENTENCE_LIST_MARK});
    }
    return line;
}

static core_str_t sentence_rest(core_str_t message, size_t place) {
    core_str_t line = {.ptr = message.ptr + place, .len = 0};
    while (place + line.len < message.len && line.ptr[line.len] != '\n') line.len++;
    return line;
}

static size_t sentence_start(core_str_t message, size_t place) {
    while (place < message.len) {
        core_str_t line = sentence_rest(message, place);
        core_str_t bare = sentence_bare(line);
        if (sentence_is_text(bare)) return (size_t)(bare.ptr - message.ptr);
        place += line.len + 1u;
    }
    return message.len;
}

static bool sentence_mark(char sign) {
    return sign == '.' || sign == '!' || sign == '?';
}

static bool sentence_ends(core_str_t line, size_t place) {
    return sentence_mark(line.ptr[place]) && (place + 1u == line.len || line.ptr[place + 1u] == ' ');
}

static sentence_span sentence_after(core_str_t message, size_t place) {
    sentence_span span = {.from = sentence_start(message, place), .stop = message.len};
    core_str_t line;
    size_t length = 0;
    if (span.from >= message.len) return span;
    line = core_str_trim(sentence_rest(message, span.from));
    while (length < line.len && !sentence_ends(line, length)) length++;
    span.stop = span.from + (length < line.len ? length + 1u : length);
    return span;
}

static size_t sentence_link_stop(core_str_t line, size_t place) {
    size_t depth = 0;
    for (; place < line.len; place++) {
        if (line.ptr[place] == '(') depth++;
        if (line.ptr[place] == ')') depth--;
        if (depth == 0) return line.ptr[place] == ')' ? place + 1u : 0;
    }
    return 0;
}

static bool sentence_link(sentence_walk *walk, size_t place) {
    core_str_t line = sentence_rest(walk->message, place);
    size_t middle = core_str_find(line, core_str_from_cstr("]"));
    size_t stop;
    if (middle == CORE_NPOS || middle < SENTENCE_LINK_LEAST) return false;
    stop = sentence_link_stop(line, middle + 1u);
    if (stop == 0) return false;
    walk->quiet = (sentence_span){.from = place + middle, .stop = place + stop};
    return true;
}

static bool sentence_holds(const sentence_walk *walk, sentence_span part) {
    bool first = part.from < walk->first.stop && part.stop > walk->first.from;
    bool second = part.from < walk->second.stop && part.stop > walk->second.from;
    return (first || second) && (part.from < walk->quiet.from || part.stop > walk->quiet.stop);
}

static void sentence_byte(core_buf_t *into, sentence_walk *walk, size_t place) {
    char sign = walk->message.ptr[place];
    if (!sentence_holds(walk, (sentence_span){.from = place, .stop = place + 1u})) return;
    if (sign == '`' || sign == '*' || (sign == '[' && sentence_link(walk, place))) return;
    core_buf_put_char(into, sign);
}

static void sentence_join(core_buf_t *into, const sentence_walk *walk) {
    char last = walk->message.ptr[walk->first.stop - 1u];
    core_buf_put_str(into, core_str_from_cstr(sentence_mark(last) || last == ':' ? " " : ". "));
}

static void sentence_say(core_buf_t *into, sentence_walk *walk) {
    size_t place = 0;
    size_t most = core_buf_len(into) + SENTENCE_FULL;
    while (place < walk->second.stop && core_buf_len(into) < most) {
        bool hide = false;
        size_t stop = place + hide_step(walk->message, place, &hide);
        if (place == walk->second.from) sentence_join(into, walk);
        if (hide && sentence_holds(walk, (sentence_span){.from = place, .stop = stop})) core_buf_put_str(into, core_str_from_cstr("***"));
        for (size_t index = place; !hide && index < stop && core_buf_len(into) < most; index++) sentence_byte(into, walk, index);
        place = stop;
    }
}

void run_screen_say_first(core_buf_t *into, core_str_t stored) {
    said_text said;
    sentence_walk walk = {0};
    if (stored.ptr == NULL || !said_open(stored, &said)) return;
    walk.message = said.message;
    walk.first = sentence_after(said.message, 0);
    walk.second = (sentence_span){.from = walk.first.stop, .stop = walk.first.stop};
    if (walk.first.stop - walk.first.from < SENTENCE_SHORT) walk.second = sentence_after(said.message, walk.first.stop);
    sentence_say(into, &walk);
}
