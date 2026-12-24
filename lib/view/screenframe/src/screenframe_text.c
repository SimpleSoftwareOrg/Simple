#include "lib/view/screenframe/src/screenframe_internal.h"

enum { TEXT_GAP_AFTER_LINES = 12, TEXT_HALF = 2 };

typedef struct text_piece {
    size_t start;
    size_t next;
    size_t bytes;
    uint32_t lines;
    uint8_t reserved[4];
} text_piece;

typedef struct text_walk {
    const screenframe_measure *measure;
    core_buf_t *room;
    screenframe_part *part;
    size_t bytes;
    uint32_t wanted;
    uint32_t pieces;
} text_walk;

static text_piece text_piece_at(const screenframe_measure *measure, size_t place) {
    text_piece piece = {.start = place, .next = place};
    bool words = false;
    while (piece.next < measure->text.len && piece.lines < SCREENFRAME_PIECE_LINES) {
        screenframe_line line = screenframe_line_at(measure, piece.next);
        size_t bytes = line.end - line.start + 1;
        if (piece.lines > 0 && piece.bytes + bytes > SCREENFRAME_PART_BYTES) break;
        if (words && line.end == line.start && piece.lines >= TEXT_GAP_AFTER_LINES) break;
        words = line.end > line.start;
        piece.bytes += bytes;
        piece.next = line.next;
        piece.lines++;
    }
    return piece;
}

static bool text_same(core_str_t words, core_str_t written) {
    size_t place = 0;
    for (size_t index = 0; index < written.len; index++) {
        bool same = place < words.len && written.ptr[index] == words.ptr[place];
        if (!same && written.ptr[index] != '\n') return false;
        if (same) place++;
    }
    return place == words.len || (place + 1 == words.len && screenframe_line_ends(words, place));
}

static bool text_write(text_walk *walk, const text_piece *piece) {
    size_t from = core_buf_len(walk->room);
    size_t place = piece->start;
    while (place < piece->next) {
        screenframe_line line = screenframe_line_at(walk->measure, place);
        if (place > piece->start) core_buf_put_char(walk->room, '\n');
        core_buf_put(walk->room, walk->measure->text.ptr + line.start, line.end - line.start);
        place = line.next;
    }
    if (core_buf_overflow(walk->room)) return false;
    core_str_t written = {.ptr = walk->room->data + from, .len = core_buf_len(walk->room) - from};
    walk->part->pieces[walk->part->piece_count] = written;
    walk->part->piece_count++;
    return text_same((core_str_t){.ptr = walk->measure->text.ptr + piece->start, .len = piece->next - piece->start}, written);
}

static bool text_take(text_walk *walk, const text_piece *piece) {
    if (piece->next == piece->start || piece->bytes > SCREENFRAME_PART_BYTES) return false;
    if (walk->pieces == 0 || walk->pieces == SCREENFRAME_PART_PIECES || walk->bytes + piece->bytes > SCREENFRAME_PART_BYTES) {
        walk->part->parts++;
        walk->pieces = 0;
        walk->bytes = 0;
    }
    walk->pieces++;
    walk->bytes += piece->bytes;
    return walk->part->parts != walk->wanted || text_write(walk, piece);
}

static bool text_walked(text_walk *walk) {
    size_t place = 0;
    while (place < walk->measure->text.len) {
        text_piece piece = text_piece_at(walk->measure, place);
        if (!text_take(walk, &piece)) return false;
        place = piece.next;
    }
    return walk->part->parts <= SCREENFRAME_PARTS_MAX && walk->part->piece_count > 0;
}

static bool text_can_be_shown(const screenframe_text *text) {
    if (text->words.len == 0 || text->words.len > SCREENFRAME_TEXT_MAX) return false;
    if (text->line < SCREENFRAME_LINE_LEAST || text->line > SCREENFRAME_LINE_MOST) return false;
    return screenframe_judge(&text->letters, text->words) == SCREENFRAME_SHOWN;
}

bool screenframe_text_part(const screenframe_text *text, core_buf_t *room, screenframe_part *part) {
    *part = (screenframe_part){0};
    if (!text_can_be_shown(text) || core_buf_overflow(room)) return false;
    size_t before = core_buf_len(room);
    screenframe_measure measure = {.text = text->words,
                                   .signs = text->letters.signs,
                                   .face = screenframe_face_of(&text->letters),
                                   .most = text->line * SCREENFRAME_LETTER_UNITS / SCREENFRAME_LINE_WHOLE * SCREENFRAME_LINE_USED};
    text_walk walk = {.measure = &measure, .room = room, .part = part, .wanted = text->part};
    if (text_walked(&walk)) return true;
    core_buf_truncate(room, before);
    *part = (screenframe_part){0};
    return false;
}

bool screenframe_long(const screenframe_letters *letters, core_str_t text, uint32_t line) {
    screenframe_measure measure = {.text = text, .signs = letters->signs, .face = screenframe_face_of(letters)};
    measure.most = line * SCREENFRAME_LETTER_UNITS / TEXT_HALF;
    uint32_t lines = 0;
    for (size_t place = 0; place < text.len && lines <= SCREENFRAME_PIECE_LINES; lines++) place = screenframe_line_at(&measure, place).next;
    return lines > SCREENFRAME_PIECE_LINES;
}
