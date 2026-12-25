#include <string.h>

#include "lib/fmt/issuetext/src/issuetext_internal.h"

enum { HASHES_MAX = 6, BOLD_LEVEL = 7, STARS = 2 };

typedef struct heading_word {
    const char *word;
    fmtissue_section section;
} heading_word;

static const heading_word words[] = {
    {"goal", FMTISSUE_GOAL},
    {"what", FMTISSUE_WHAT},
    {"scope", FMTISSUE_WHAT},
    {"not in it", FMTISSUE_NOT_IN_IT},
    {"not in scope", FMTISSUE_NOT_IN_IT},
    {"out of scope", FMTISSUE_NOT_IN_IT},
    {"done when", FMTISSUE_DONE_WHEN},
    {"acceptance", FMTISSUE_DONE_WHEN},
    {"order", FMTISSUE_ORDER},
    {"depends on", FMTISSUE_DEPENDS_ON},
    {"needs first", FMTISSUE_DEPENDS_ON},
    {"epic", FMTISSUE_EPIC},
};

static bool is_stop(char sign) {
    return sign == '.' || sign == ':';
}

static fmtissue_section section_of(const char *text, uint32_t start, uint32_t end) {
    fmtissue_place name = fmtissue_trim(text, start, end);
    if (name.length > 0 && is_stop(text[name.start + name.length - 1u])) {
        name = fmtissue_trim(text, name.start, name.start + name.length - 1u);
    }
    fmtissue_line line = {text, name.start, name.start + name.length};
    for (uint32_t place = 0; place < sizeof words / sizeof words[0]; place++) {
        if (strlen(words[place].word) == name.length && fmtissue_word_at(&line, line.at, words[place].word)) return words[place].section;
    }
    return FMTISSUE_OTHER;
}

static fmtissue_heading hash_heading(const fmtissue_line *line, uint32_t level) {
    uint32_t name = line->at + level;
    if (level > HASHES_MAX || name == line->end || !fmtissue_is_blank(line->text[name])) return (fmtissue_heading){0};
    return (fmtissue_heading){section_of(line->text, name, line->end), level, line->end};
}

static uint32_t close_of(const fmtissue_line *line, uint32_t first) {
    uint32_t place = first;
    while (place < line->end && !fmtissue_word_at(line, place, "**")) place++;
    return place;
}

static bool stands_alone(const fmtissue_line *line, uint32_t close, fmtissue_section section) {
    uint32_t past = close + STARS;
    if (past == line->end || is_stop(line->text[close - 1u])) return true;
    return section != FMTISSUE_OTHER && fmtissue_past_remark(line, past) == line->end;
}

static fmtissue_heading bold_heading(const fmtissue_line *line) {
    uint32_t name = line->at + STARS;
    if (!fmtissue_word_at(line, line->at, "**")) return (fmtissue_heading){0};
    uint32_t close = close_of(line, name);
    if (close == name || close == line->end) return (fmtissue_heading){0};
    uint32_t past = close + STARS;
    fmtissue_section section = section_of(line->text, name, close);
    if (past < line->end && is_stop(line->text[past])) past++;
    else if (!stands_alone(line, close, section)) return (fmtissue_heading){0};
    return (fmtissue_heading){section, BOLD_LEVEL, past};
}

fmtissue_heading fmtissue_heading_of(const fmtissue_line *line) {
    uint32_t hashes = fmtissue_run_of(line, line->at, '#');
    return hashes > 0 ? hash_heading(line, hashes) : bold_heading(line);
}
