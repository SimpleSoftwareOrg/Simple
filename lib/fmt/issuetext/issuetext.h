#ifndef LIB_FMT_ISSUETEXT_ISSUETEXT_H
#define LIB_FMT_ISSUETEXT_ISSUETEXT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { FMTISSUE_BYTES = 32768, FMTISSUE_PIECES = 64, FMTISSUE_BOXES = 64, FMTISSUE_NUMBERS = 128 };

typedef enum {
    FMTISSUE_OTHER = 0,
    FMTISSUE_GOAL,
    FMTISSUE_WHAT,
    FMTISSUE_NOT_IN_IT,
    FMTISSUE_DONE_WHEN,
    FMTISSUE_ORDER,
    FMTISSUE_DEPENDS_ON,
    FMTISSUE_EPIC
} fmtissue_section;

typedef enum { FMTISSUE_AFTER = 1, FMTISSUE_NEEDS, FMTISSUE_CHILD, FMTISSUE_PARENT } fmtissue_tie;

typedef struct fmtissue_place {
    uint32_t start;
    uint32_t length;
} fmtissue_place;

typedef struct fmtissue_piece {
    fmtissue_place place;
    fmtissue_section section;
} fmtissue_piece;

typedef struct fmtissue_box {
    fmtissue_place place;
    bool ticked;
    uint8_t reserved[3];
} fmtissue_box;

typedef struct fmtissue_number {
    fmtissue_place project;
    fmtissue_place place;
    uint32_t number;
    fmtissue_tie tie;
    bool ticked;
    uint8_t reserved[3];
} fmtissue_number;

typedef struct fmtissue {
    fmtissue_piece pieces[FMTISSUE_PIECES];
    fmtissue_box boxes[FMTISSUE_BOXES];
    fmtissue_number numbers[FMTISSUE_NUMBERS];
    fmtissue_number parent;
    uint32_t piece_count;
    uint32_t box_count;
    uint32_t number_count;
    uint32_t pieces_cut;
    uint32_t boxes_cut;
    uint32_t numbers_cut;
    uint32_t parents;
} fmtissue;

_Static_assert(sizeof(fmtissue) == 5176, "the parts are 5,176 bytes without a gap");

__attribute__((warn_unused_result)) bool fmtissue_read(core_str_t text, fmtissue *parts);
__attribute__((warn_unused_result)) const fmtissue_piece *fmtissue_piece_of(const fmtissue *parts, fmtissue_section section);

#endif
