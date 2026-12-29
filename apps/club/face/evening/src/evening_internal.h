#ifndef APPS_CLUB_FACE_EVENING_SRC_EVENING_INTERNAL_H
#define APPS_CLUB_FACE_EVENING_SRC_EVENING_INTERNAL_H

#include "apps/club/face/evening/evening.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { EVENING_UTF8_CONT_MASK = 0xC0, EVENING_UTF8_CONT_BITS = 0x80 };

typedef struct evening_slot {
    const rows_data *data;
    rows_place place;
} evening_slot;

typedef struct evening_work {
    rows *builder;
    const evening_events_ask *ask;
    char *room;
    char *first_digits;
    char *second_digits;
} evening_work;

__attribute__((warn_unused_result)) bool evening_bit(uint64_t mask, uint32_t index);
__attribute__((warn_unused_result)) uint64_t evening_with_bit(uint64_t mask, uint32_t index);
__attribute__((warn_unused_result)) bool evening_open_inner(evening_slot parent, const rows_table *table, rows_data *inner);
__attribute__((warn_unused_result)) core_str_t evening_cell(evening_slot slot, const char *name, char digits[ROWS_DIGITS_BYTES]);
__attribute__((warn_unused_result)) bool evening_is_known(core_str_t text, const char *unknown);
void evening_put_masked_text(core_buf_t *out, core_str_t body, size_t limit);
void evening_emit_one_event(const evening_work *work, evening_slot slot, uint32_t position);
void evening_emit_work(const evening_work *work, core_str_t event_id);
void evening_emit_door(const evening_work *work, evening_slot slot);

#endif
