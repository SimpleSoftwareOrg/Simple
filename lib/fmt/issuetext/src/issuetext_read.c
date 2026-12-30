#include <string.h>

#include "lib/fmt/issuetext/src/issuetext_internal.h"

enum { NO_LEVEL = 8, FENCE_LEAST = 3 };

typedef struct fmtissue_walk {
    fmtissue *parts;
    const char *text;
    fmtissue_section section;
    uint32_t level;
    uint32_t begin;
    uint32_t fence;
    char sign;
} fmtissue_walk;

static void close_piece(const fmtissue_walk *walk, uint32_t end) {
    fmtissue *parts = walk->parts;
    fmtissue_piece piece = {fmtissue_trim(walk->text, walk->begin, end), walk->section};
    if (piece.section == FMTISSUE_OTHER && piece.place.length == 0) return;
    if (parts->piece_count == FMTISSUE_PIECES) {
        parts->pieces_cut++;
        return;
    }
    parts->pieces[parts->piece_count] = piece;
    parts->piece_count++;
}

static void in_fence(fmtissue_walk *walk, const fmtissue_line *line, uint32_t first) {
    uint32_t run = fmtissue_run_of(line, first, walk->sign);
    if (run >= walk->fence && first + run == line->end) walk->fence = 0;
}

static bool has_tick(const fmtissue_line *line, uint32_t at) {
    while (at < line->end && line->text[at] != '`') at++;
    return at < line->end;
}

static bool open_fence(fmtissue_walk *walk, const fmtissue_line *line, uint32_t first) {
    char sign = line->text[first];
    uint32_t run = fmtissue_run_of(line, first, sign);
    if ((sign != '`' && sign != '~') || run < FENCE_LEAST) return false;
    if (sign == '`' && has_tick(line, first + run)) return false;
    walk->fence = run;
    walk->sign = sign;
    return true;
}

static uint32_t take_heading(fmtissue_walk *walk, const fmtissue_line *line) {
    fmtissue_heading heading = fmtissue_heading_of(line);
    if (heading.level == 0) return line->at;
    bool known = heading.section != FMTISSUE_OTHER;
    if (known || heading.level <= walk->level) {
        close_piece(walk, line->at);
        walk->section = heading.section;
        walk->level = heading.level;
        walk->begin = known ? heading.past : line->at;
    }
    return heading.past;
}

static void take_text(fmtissue_walk *walk, fmtissue_line line) {
    uint32_t first = fmtissue_blanks(&line, line.at);
    if (walk->fence > 0) {
        in_fence(walk, &line, first);
        return;
    }
    uint32_t item = fmtissue_past_markers(&line, first);
    if (open_fence(walk, &line, item) || line.text[item] == '>') return;
    line.at = take_heading(walk, &line);
    fmtissue_take_line(walk->parts, walk->section, line);
}

static uint32_t stop_of(const char *text, uint32_t start, uint32_t length) {
    while (start < length && text[start] != '\n') start++;
    return start;
}

bool fmtissue_read(core_str_t text, fmtissue *parts) {
    if (parts == NULL) return false;
    memset(parts, 0, sizeof *parts);
    if (text.len > FMTISSUE_BYTES || (text.ptr == NULL && text.len > 0)) return false;
    fmtissue_walk walk = {.parts = parts, .text = text.ptr, .level = NO_LEVEL};
    uint32_t length = text.len & UINT32_MAX;
    uint32_t stop = 0;
    for (uint32_t start = 0; start < length; start = stop + 1u) {
        stop = stop_of(text.ptr, start, length);
        fmtissue_place kept = fmtissue_trim(text.ptr, start, stop);
        if (kept.length > 0) take_text(&walk, (fmtissue_line){text.ptr, start, kept.start + kept.length});
    }
    close_piece(&walk, length);
    return true;
}

const fmtissue_piece *fmtissue_piece_of(const fmtissue *parts, fmtissue_section section) {
    for (uint32_t place = 0; place < parts->piece_count; place++) {
        const fmtissue_piece *piece = &parts->pieces[place];
        if (piece->section == section && piece->place.length > 0) return piece;
    }
    return NULL;
}
