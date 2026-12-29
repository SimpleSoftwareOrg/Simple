#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_PIECES_KNOWHOW_PIECES_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_PIECES_KNOWHOW_PIECES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    KNOWHOW_PIECE_STEP = 1,
    KNOWHOW_PIECE_HEADING = 2,
    KNOWHOW_PIECE_POINT = 3,
    KNOWHOW_PIECE_TEXT = 4
};

enum {
    KNOWHOW_PIECE_BYTES_MAX = 800,
    KNOWHOW_PIECES_MAX = 4096,
    KNOWHOW_PIECES_TEXT_MAX = 1048576
};

typedef struct knowhow_piece {
    uint32_t start;
    uint16_t bytes;
    uint16_t number;
    uint8_t kind;
    bool continued;
    uint8_t reserved[6];
} knowhow_piece;

typedef struct knowhow_pieces {
    core_str_t steps;
    core_str_t body;
    size_t offset;
    size_t pending_start;
    uint16_t step_number;
    uint16_t pending_number;
    uint16_t emitted;
    uint8_t pending_kind;
    bool in_body;
    bool pending;
    bool continued;
    bool done;
    bool cut;
    uint8_t reserved[4];
} knowhow_pieces;

_Static_assert(sizeof(knowhow_piece) == 16, "knowhow_piece must be 16 bytes");

void knowhow_pieces_open(knowhow_pieces *walk, core_str_t steps, core_str_t body);
__attribute__((warn_unused_result)) bool knowhow_pieces_next(knowhow_pieces *walk, knowhow_piece *piece);
__attribute__((warn_unused_result)) bool knowhow_pieces_cut(const knowhow_pieces *walk);
__attribute__((warn_unused_result)) size_t knowhow_pieces_plain(core_str_t source, char *place, size_t room);

#endif
