#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/listframe/src/listframe_internal.h"

enum { LISTFRAME_HALF = 2, LISTFRAME_WORD = 4, LISTFRAME_WIDE = 8, LISTFRAME_SUMS_BYTES = LISTFRAME_SYSTEMS * LISTFRAME_WIDE };

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the fields of a frame lie as in memory");

static const listframe_field listframe_sign_fields[] = {
    {offsetof(listframe, body.sign.cluster), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.list), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.machine), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.disk), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.boot), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.writer), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.group_crc), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.end), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.group), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.past), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.sums_place), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.sum_count), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.jobs), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.marks), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.crash.times), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.crash.system), LISTFRAME_HALF},
    {offsetof(listframe, body.sign.crash.kind), LISTFRAME_HALF},
    {offsetof(listframe, body.sign.crash.length), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.crash.cluster), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.crash.writer), LISTFRAME_WORD},
    {offsetof(listframe, body.sign.crash.number), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.crash.place), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.crash.digest), LISTFRAME_WIDE},
    {offsetof(listframe, body.sign.sums), LISTFRAME_SUMS_BYTES},
};

static const listframe_field listframe_piece_fields[] = {
    {offsetof(listframe, body.piece.list), LISTFRAME_WORD},
    {offsetof(listframe, body.piece.writer), LISTFRAME_WORD},
    {offsetof(listframe, body.piece.place), LISTFRAME_WIDE},
    {offsetof(listframe, body.piece.whole), LISTFRAME_WORD},
    {offsetof(listframe, body.piece.begin), LISTFRAME_WORD},
};

static const listframe_field listframe_stored_fields[] = {
    {offsetof(listframe, body.stored.list), LISTFRAME_WORD},
    {offsetof(listframe, body.stored.writer), LISTFRAME_WORD},
    {offsetof(listframe, body.stored.place), LISTFRAME_WIDE},
    {offsetof(listframe, body.stored.answer), LISTFRAME_WORD},
};

static const listframe_field listframe_ask_fields[] = {
    {offsetof(listframe, body.ask.digest), LISTFRAME_DIGEST_BYTES},
    {offsetof(listframe, body.ask.begin), LISTFRAME_WIDE},
};

static const listframe_field listframe_part_fields[] = {
    {offsetof(listframe, body.part.digest), LISTFRAME_DIGEST_BYTES},
    {offsetof(listframe, body.part.whole), LISTFRAME_WIDE},
    {offsetof(listframe, body.part.begin), LISTFRAME_WIDE},
};

static const listframe_field listframe_tail_fields[] = {
    {offsetof(listframe, body.tail.generation), LISTFRAME_WORD},
    {offsetof(listframe, name.len), LISTFRAME_HALF},
    {offsetof(listframe, body.tail.last), LISTFRAME_HALF},
    {offsetof(listframe, body.tail.begin), LISTFRAME_WIDE},
    {offsetof(listframe, body.tail.whole), LISTFRAME_WIDE},
    {offsetof(listframe, body.tail.digest), LISTFRAME_DIGEST_BYTES},
};

static const listframe_field listframe_tail_at_fields[] = {
    {offsetof(listframe, body.tail_at.generation), LISTFRAME_WORD},
    {offsetof(listframe, name.len), LISTFRAME_HALF},
    {offsetof(listframe, body.tail_at.answer), LISTFRAME_HALF},
    {offsetof(listframe, body.tail_at.begin), LISTFRAME_WIDE},
};

static const listframe_field listframe_tail_drop_fields[] = {
    {offsetof(listframe, body.tail_drop.generation), LISTFRAME_WORD},
    {offsetof(listframe, name.len), LISTFRAME_HALF},
    {offsetof(listframe, body.tail_drop.step), LISTFRAME_HALF},
};

static const listframe_field listframe_vote_fields[] = {
    {offsetof(listframe, body.vote.list), LISTFRAME_WORD},
};

static const listframe_row listframe_rows[] = {
    {LISTFRAME_SIGN, 0, false, sizeof listframe_sign_fields / sizeof(listframe_field), listframe_sign_fields, listframe_sign_sound},
    {LISTFRAME_PIECE, LISTFRAME_PIECE_BYTES, false, sizeof listframe_piece_fields / sizeof(listframe_field), listframe_piece_fields, listframe_piece_sound},
    {LISTFRAME_STORED, 0, false, sizeof listframe_stored_fields / sizeof(listframe_field), listframe_stored_fields, listframe_stored_sound},
    {LISTFRAME_ASK, 0, false, sizeof listframe_ask_fields / sizeof(listframe_field), listframe_ask_fields, listframe_ask_sound},
    {LISTFRAME_PART, LISTFRAME_PIECE_BYTES, false, sizeof listframe_part_fields / sizeof(listframe_field), listframe_part_fields, listframe_part_sound},
    {LISTFRAME_TAIL, LISTFRAME_TAIL_BYTES, true, sizeof listframe_tail_fields / sizeof(listframe_field), listframe_tail_fields, listframe_tail_sound},
    {LISTFRAME_TAIL_AT, 0, true, sizeof listframe_tail_at_fields / sizeof(listframe_field), listframe_tail_at_fields, listframe_tail_at_sound},
    {LISTFRAME_TAIL_DROP, 0, true, sizeof listframe_tail_drop_fields / sizeof(listframe_field), listframe_tail_drop_fields, listframe_tail_drop_sound},
    {LISTFRAME_VOTE, LISTFRAME_VOTE_BYTES, false, sizeof listframe_vote_fields / sizeof(listframe_field), listframe_vote_fields, listframe_vote_sound},
};

const listframe_row *listframe_row_of(uint32_t kind) {
    for (size_t index = 0; index < sizeof listframe_rows / sizeof listframe_rows[0]; index++) {
        if (listframe_rows[index].kind == kind) {
            return &listframe_rows[index];
        }
    }
    return NULL;
}

uint32_t listframe_fixed(const listframe_row *row) {
    uint32_t fixed = 0;
    for (uint32_t index = 0; index < row->field_count; index++) {
        fixed += row->fields[index].bytes;
    }
    return fixed;
}

uint32_t listframe_put_fields(const listframe_row *row, unsigned char *body, const listframe *from) {
    const unsigned char *source = (const unsigned char *)from;
    uint32_t used = 0;
    for (uint32_t index = 0; index < row->field_count; index++) {
        memcpy(body + used, source + row->fields[index].offset, row->fields[index].bytes);
        used += row->fields[index].bytes;
    }
    return used;
}

uint32_t listframe_take_fields(const listframe_row *row, const unsigned char *body, listframe *into) {
    unsigned char *target = (unsigned char *)into;
    uint32_t used = 0;
    for (uint32_t index = 0; index < row->field_count; index++) {
        memcpy(target + row->fields[index].offset, body + used, row->fields[index].bytes);
        used += row->fields[index].bytes;
    }
    return used;
}
