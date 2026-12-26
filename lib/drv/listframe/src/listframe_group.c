#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/listframe/src/listframe_internal.h"

enum { LISTFRAME_MARK_BITS = 64 };

_Static_assert((LISTFRAME_GROUP_MOST + LISTFRAME_PIECE_BYTES - 1) / LISTFRAME_PIECE_BYTES <= LISTFRAME_GROUP_WORDS * LISTFRAME_MARK_BITS,
               "each piece of the largest group has a mark");

void listframe_group_begin(listframe_group *group, unsigned char *bytes, uint32_t cap) {
    memset(group, 0, sizeof *group);
    group->bytes = bytes;
    group->cap = cap;
}

static void listframe_group_start(listframe_group *group, const listframe_piece *piece) {
    group->list = piece->list;
    group->writer = piece->writer;
    group->place = piece->place;
    group->whole = piece->whole;
    group->missing = (piece->whole + LISTFRAME_PIECE_BYTES - 1u) / LISTFRAME_PIECE_BYTES;
}

static bool listframe_group_same(const listframe_group *group, const listframe_piece *piece) {
    return group->list == piece->list && group->writer == piece->writer && group->place == piece->place && group->whole == piece->whole;
}

static void listframe_group_put(listframe_group *group, const listframe *frame) {
    uint32_t number = frame->body.piece.begin / LISTFRAME_PIECE_BYTES;
    uint64_t *marks = &group->marks[number / LISTFRAME_MARK_BITS];
    uint64_t bit = (uint64_t)1 << number % LISTFRAME_MARK_BITS;
    if ((*marks & bit) == 0u) {
        memcpy(group->bytes + frame->body.piece.begin, frame->bytes, frame->count);
        *marks |= bit;
        group->missing--;
    }
}

listframe_together listframe_group_take(listframe_group *group, const listframe *piece) {
    const listframe_piece *head = &piece->body.piece;
    const listframe_row *row = piece->kind == LISTFRAME_PIECE ? listframe_row_of(LISTFRAME_PIECE) : NULL;
    if (row == NULL || listframe_judge(row, piece) != LISTFRAME_OK) {
        return LISTFRAME_OTHER;
    }
    if (group->whole == 0u && head->whole > group->cap) {
        return LISTFRAME_NO_ROOM;
    }
    if (group->whole == 0u) {
        listframe_group_start(group, head);
    }
    if (!listframe_group_same(group, head)) {
        return LISTFRAME_OTHER;
    }
    listframe_group_put(group, piece);
    return group->missing == 0u ? LISTFRAME_WHOLE : LISTFRAME_WAITS;
}
