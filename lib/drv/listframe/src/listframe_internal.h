#ifndef LIB_DRV_LISTFRAME_SRC_LISTFRAME_INTERNAL_H
#define LIB_DRV_LISTFRAME_SRC_LISTFRAME_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/listframe/listframe.h"

enum { LISTFRAME_FILE_HEAD_BYTES = 64, LISTFRAME_PLACE_STEP = 8 };

typedef struct listframe_field {
    uint32_t offset;
    uint32_t bytes;
} listframe_field;

typedef struct listframe_row {
    listframe_kind kind;
    uint32_t most;
    bool named;
    uint32_t field_count;
    const listframe_field *fields;
    bool (*sound)(const listframe *frame);
} listframe_row;

__attribute__((warn_unused_result)) uint32_t listframe_sum(const unsigned char *bytes, uint32_t length);

__attribute__((warn_unused_result)) const listframe_row *listframe_row_of(uint32_t kind);
__attribute__((warn_unused_result)) uint32_t listframe_fixed(const listframe_row *row);
__attribute__((warn_unused_result)) uint32_t listframe_put_fields(const listframe_row *row, unsigned char *body, const listframe *from);
__attribute__((warn_unused_result)) uint32_t listframe_take_fields(const listframe_row *row, const unsigned char *body, listframe *into);

__attribute__((warn_unused_result)) bool listframe_sign_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_piece_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_stored_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_ask_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_part_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_tail_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_tail_at_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_tail_drop_sound(const listframe *frame);
__attribute__((warn_unused_result)) bool listframe_vote_sound(const listframe *frame);
__attribute__((warn_unused_result)) listframe_rc listframe_judge(const listframe_row *row, const listframe *frame);

#endif
