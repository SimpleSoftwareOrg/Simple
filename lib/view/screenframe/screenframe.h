#ifndef LIB_VIEW_SCREENFRAME_SCREENFRAME_H
#define LIB_VIEW_SCREENFRAME_SCREENFRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    SCREENFRAME_SIGNS_VERSION = 1,
    SCREENFRAME_SIGNS_BYTES_MAX = 262144,
    SCREENFRAME_FACES_MAX = 8,
    SCREENFRAME_NAME_MAX = 32,
    SCREENFRAME_SPANS_MAX = 512,
    SCREENFRAME_WIDTHS_MAX = 8192,
    SCREENFRAME_BLANKS_MAX = 64,
    SCREENFRAME_SPACES_MAX = 16,
    SCREENFRAME_LETTER_UNITS = 10000,
    SCREENFRAME_TEXT_MAX = 8192,
    SCREENFRAME_LINE_LEAST = 6,
    SCREENFRAME_LINE_MOST = 80,
    SCREENFRAME_PIECE_LINES = 21,
    SCREENFRAME_PART_PIECES = 64,
    SCREENFRAME_PART_BYTES = 2000,
    SCREENFRAME_PARTS_MAX = 99
};

typedef struct screenframe_range {
    uint64_t first;
    uint64_t last;
} screenframe_range;

typedef struct screenframe_span {
    uint64_t first;
    uint64_t count;
    uint64_t start;
} screenframe_span;

typedef struct screenframe_face {
    char family[SCREENFRAME_NAME_MAX];
    char weight[SCREENFRAME_NAME_MAX];
    size_t family_bytes;
    size_t weight_bytes;
    uint32_t span_start;
    uint32_t span_count;
} screenframe_face;

typedef struct screenframe_signs {
    screenframe_face faces[SCREENFRAME_FACES_MAX];
    screenframe_span spans[SCREENFRAME_SPANS_MAX];
    screenframe_range blanks[SCREENFRAME_BLANKS_MAX];
    screenframe_range spaces[SCREENFRAME_SPACES_MAX];
    uint64_t widths[SCREENFRAME_WIDTHS_MAX];
    uint32_t face_count;
    uint32_t span_count;
    uint32_t blank_count;
    uint32_t space_count;
    uint32_t width_count;
    uint8_t reserved[4];
} screenframe_signs;

typedef struct screenframe_letters {
    const screenframe_signs *signs;
    core_str_t family;
    core_str_t weight;
    bool of_this_page;
    bool as_they_stand;
    uint8_t reserved[6];
} screenframe_letters;

typedef enum { SCREENFRAME_CANNOT = 0, SCREENFRAME_HIDDEN, SCREENFRAME_SHOWN } screenframe_showing;

typedef struct screenframe_text {
    core_str_t words;
    screenframe_letters letters;
    uint32_t line;
    uint32_t part;
} screenframe_text;

typedef struct screenframe_part {
    core_str_t pieces[SCREENFRAME_PART_PIECES];
    uint32_t piece_count;
    uint32_t parts;
} screenframe_part;

bool screenframe_signs_read(screenframe_signs *signs, core_str_t file, core_arena_t *arena);
bool screenframe_letters_known(const screenframe_letters *letters);
screenframe_showing screenframe_judge(const screenframe_letters *letters, core_str_t text);
bool screenframe_text_part(const screenframe_text *text, core_buf_t *room, screenframe_part *part);

#endif
