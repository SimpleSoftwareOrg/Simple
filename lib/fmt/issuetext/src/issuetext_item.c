#include "lib/fmt/issuetext/src/issuetext_internal.h"

enum { BOX_BYTES = 3 };

static uint32_t past_marker(const fmtissue_line *line, uint32_t at) {
    uint32_t place = at;
    while (place < line->end && fmtissue_is_digit(line->text[place])) place++;
    if (place == line->end) return at;
    char sign = line->text[place];
    bool marks = place == at ? sign == '-' || sign == '*' || sign == '+' : sign == '.' || sign == ')';
    uint32_t past = fmtissue_blanks(line, place + 1u);
    return marks && past > place + 1u ? past : at;
}

uint32_t fmtissue_past_markers(const fmtissue_line *line, uint32_t at) {
    uint32_t past = past_marker(line, at);
    while (past > at) {
        at = past;
        past = past_marker(line, at);
    }
    return at;
}

static bool box_of(const fmtissue_line *line, fmtissue_box *box) {
    const char *signs = line->text + line->at;
    if (line->end - line->at < BOX_BYTES || signs[0] != '[' || signs[BOX_BYTES - 1] != ']') return false;
    if (signs[1] != ' ' && signs[1] != 'x' && signs[1] != 'X') return false;
    uint32_t behind = line->at + BOX_BYTES;
    uint32_t past = fmtissue_blanks(line, behind);
    if (past == behind && past < line->end) return false;
    *box = (fmtissue_box){.place = {past, line->end - past}, .ticked = signs[1] != ' '};
    return true;
}

static void keep_box(fmtissue *parts, const fmtissue_box *box) {
    if (parts->box_count == FMTISSUE_BOXES) {
        parts->boxes_cut++;
        return;
    }
    parts->boxes[parts->box_count] = *box;
    parts->box_count++;
}

static void take_child(fmtissue *parts, fmtissue_line line, const fmtissue_box *box) {
    fmtissue_number number;
    line.at = box->place.start;
    if (!fmtissue_reference(&line, &number)) return;
    number.tie = FMTISSUE_CHILD;
    number.ticked = box->ticked;
    fmtissue_keep_number(parts, &number);
}

static void take_order(fmtissue *parts, fmtissue_line line) {
    static const char after[] = "after ";
    if (!fmtissue_word_at(&line, line.at, after)) return;
    line.at = fmtissue_blanks(&line, line.at + (sizeof after - 1u));
    fmtissue_take_list(parts, line, FMTISSUE_AFTER);
}

static void take_item(fmtissue *parts, fmtissue_section section, fmtissue_line line) {
    fmtissue_number number;
    if (section == FMTISSUE_DEPENDS_ON) fmtissue_take_list(parts, line, FMTISSUE_NEEDS);
    if (section == FMTISSUE_ORDER) take_order(parts, line);
    if (section == FMTISSUE_EPIC && fmtissue_reference(&line, &number)) fmtissue_keep_parent(parts, &number);
}

void fmtissue_take_line(fmtissue *parts, fmtissue_section section, fmtissue_line line) {
    fmtissue_box box;
    uint32_t first = fmtissue_blanks(&line, line.at);
    line.at = past_marker(&line, first);
    if (line.at == first || !box_of(&line, &box)) take_item(parts, section, line);
    else if (section == FMTISSUE_DONE_WHEN) keep_box(parts, &box);
    else take_child(parts, line, &box);
    fmtissue_take_parents(parts, line);
}
