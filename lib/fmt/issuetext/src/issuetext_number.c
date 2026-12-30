#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/issuetext/src/issuetext_internal.h"

enum { AND_BYTES = sizeof "and " - 1, SENTENCE_END = sizeof ". " - 1 };

static bool is_word(char sign) {
    unsigned char byte = (unsigned char)core_ascii_lower(sign);
    return fmtissue_is_digit(sign) || (byte >= 'a' && byte <= 'z') || byte == '_';
}

static bool is_name(char sign) {
    return is_word(sign) || sign == '.' || sign == '-' || sign == '/';
}

static uint32_t hash_of(const fmtissue_line *line) {
    uint32_t place = line->at;
    uint32_t slashes = 0;
    for (; place < line->end && is_name(line->text[place]); place++) slashes += line->text[place] == '/' ? 1u : 0u;
    if (place == line->end || line->text[place] != '#' || place == line->at) return place;
    return slashes == 1 && line->text[line->at] != '/' && line->text[place - 1u] != '/' ? place : line->end;
}

static uint32_t value_end(const fmtissue_line *line, uint32_t first, uint32_t *value) {
    uint32_t place = first;
    uint64_t sum = 0;
    for (; place < line->end && fmtissue_is_digit(line->text[place]) && sum <= UINT32_MAX; place++) {
        sum = sum * CORE_DECIMAL_BASE + (uint64_t)((unsigned char)line->text[place] - '0');
    }
    if (sum == 0 || sum > UINT32_MAX || line->text[first] == '0') return first;
    if (place < line->end && is_word(line->text[place])) return first;
    *value = sum & UINT32_MAX;
    return place;
}

bool fmtissue_reference(fmtissue_line *line, fmtissue_number *number) {
    uint32_t value = 0;
    uint32_t hash = hash_of(line);
    if (hash == line->end || line->text[hash] != '#') return false;
    uint32_t past = value_end(line, hash + 1u, &value);
    if (past == hash + 1u) return false;
    *number = (fmtissue_number){.project = {line->at, hash - line->at}, .place = {line->at, past - line->at}, .number = value};
    line->at = past;
    return true;
}

void fmtissue_keep_number(fmtissue *parts, const fmtissue_number *number) {
    if (parts->number_count == FMTISSUE_NUMBERS) {
        parts->numbers_cut++;
        return;
    }
    parts->numbers[parts->number_count] = *number;
    parts->number_count++;
}

void fmtissue_keep_parent(fmtissue *parts, const fmtissue_number *number) {
    parts->parents++;
    if (parts->parents == 1) {
        parts->parent = *number;
        parts->parent.tie = FMTISSUE_PARENT;
    }
}

static uint32_t past_joint(const fmtissue_line *line, uint32_t at) {
    bool comma = at < line->end && line->text[at] == ',';
    if (comma) at = fmtissue_blanks(line, at + 1u);
    if (fmtissue_word_at(line, at, "and ")) return fmtissue_blanks(line, at + AND_BYTES);
    return comma ? at : line->end;
}

void fmtissue_take_list(fmtissue *parts, fmtissue_line line, fmtissue_tie tie) {
    fmtissue_number number;
    while (fmtissue_reference(&line, &number)) {
        number.tie = tie;
        fmtissue_keep_number(parts, &number);
        line.at = past_joint(&line, fmtissue_past_remark(&line, line.at));
    }
}

static uint32_t past_code(const fmtissue_line *line, uint32_t at) {
    uint32_t open = fmtissue_run_of(line, at, '`');
    uint32_t place = at + open;
    while (place < line->end) {
        uint32_t run = fmtissue_run_of(line, place, '`');
        if (run == open) return place + run;
        place += run > 0 ? run : 1u;
    }
    return at + open;
}

static bool starts_sentence(const fmtissue_line *line, uint32_t place) {
    if (place == line->at) return true;
    return place >= line->at + SENTENCE_END && line->text[place - 1u] == ' ' && line->text[place - SENTENCE_END] == '.';
}

static void take_parent(fmtissue *parts, const fmtissue_line *line, uint32_t at) {
    fmtissue_number number;
    fmtissue_line rest = {line->text, fmtissue_blanks(line, at), line->end};
    if (fmtissue_reference(&rest, &number)) fmtissue_keep_parent(parts, &number);
}

void fmtissue_take_parents(fmtissue *parts, fmtissue_line line) {
    static const char part_of[] = "part of ";
    uint32_t place = line.at;
    while (place < line.end) {
        bool starts = starts_sentence(&line, place);
        if (starts && fmtissue_word_at(&line, place, part_of)) take_parent(parts, &line, place + (sizeof part_of - 1u));
        place = line.text[place] == '`' ? past_code(&line, place) : place + 1u;
    }
}
