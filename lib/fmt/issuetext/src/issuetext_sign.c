#include "lib/base/core/parse.h"
#include "lib/fmt/issuetext/src/issuetext_internal.h"

bool fmtissue_is_blank(char sign) {
    return sign == ' ' || sign == '\t';
}

bool fmtissue_is_digit(char sign) {
    unsigned char byte = (unsigned char)sign;
    return byte >= '0' && byte <= '9';
}

uint32_t fmtissue_blanks(const fmtissue_line *line, uint32_t at) {
    while (at < line->end && fmtissue_is_blank(line->text[at])) at++;
    return at;
}

uint32_t fmtissue_run_of(const fmtissue_line *line, uint32_t at, char sign) {
    uint32_t count = 0;
    while (at + count < line->end && line->text[at + count] == sign) count++;
    return count;
}

static bool is_space(char sign) {
    return fmtissue_is_blank(sign) || sign == '\n' || sign == '\r' || sign == '\v' || sign == '\f';
}

fmtissue_place fmtissue_trim(const char *text, uint32_t start, uint32_t end) {
    while (start < end && is_space(text[start])) start++;
    while (end > start && is_space(text[end - 1u])) end--;
    return (fmtissue_place){start, end - start};
}

bool fmtissue_word_at(const fmtissue_line *line, uint32_t at, const char *word) {
    for (; *word != '\0'; word++) {
        if (at >= line->end || core_ascii_lower(line->text[at]) != *word) return false;
        at++;
    }
    return true;
}

uint32_t fmtissue_past_remark(const fmtissue_line *line, uint32_t at) {
    uint32_t first = fmtissue_blanks(line, at);
    uint32_t depth = 0;
    if (first == line->end || line->text[first] != '(') return first;
    for (uint32_t place = first; place < line->end; place++) {
        if (line->text[place] == '(') depth++;
        if (line->text[place] == ')') depth--;
        if (depth == 0) return fmtissue_blanks(line, place + 1u);
    }
    return line->end;
}
