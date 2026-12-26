#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_PIECES_SRC_KNOWHOW_PIECES_INTERNAL_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_PIECES_SRC_KNOWHOW_PIECES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

bool knowhow_pieces_is_blank(unsigned char byte);
bool knowhow_pieces_is_line_blank(unsigned char byte);
bool knowhow_pieces_is_cont(unsigned char byte);
size_t knowhow_pieces_skip_blanks(core_str_t text, size_t start);

#endif
