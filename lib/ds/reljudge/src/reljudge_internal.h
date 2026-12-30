#ifndef LIB_DS_RELJUDGE_SRC_RELJUDGE_INTERNAL_H
#define LIB_DS_RELJUDGE_SRC_RELJUDGE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/reljudge/reljudge.h"

typedef __int128 reljudge_wide;

typedef struct reljudge_work {
    const reljudge_book *book;
    const reljudge_step *step;
    reljudge_answer answer;
} reljudge_work;

typedef struct reljudge_spot {
    const reljudge_kind *kind;
    const reljudge_record *before;
    const reljudge_record *after;
    uint32_t field;
    uint32_t item_start;
} reljudge_spot;

typedef struct reljudge_room {
    uint64_t applied;
    uint64_t allowed;
    bool may_stay;
} reljudge_room;

__attribute__((warn_unused_result)) const reljudge_kind *reljudge_kind_of(const reljudge_book *book, uint16_t kind);
__attribute__((warn_unused_result)) bool reljudge_record_fits(const reljudge_kind *kind, const reljudge_record *record);
__attribute__((warn_unused_result)) bool reljudge_is_number(reljudge_sort sort);
__attribute__((warn_unused_result)) uint64_t reljudge_bits(const unsigned char *bytes, const reljudge_field *field);
__attribute__((warn_unused_result)) reljudge_wide reljudge_number(uint64_t bits, reljudge_sort sort);

__attribute__((warn_unused_result)) uint64_t reljudge_rows_with(const reljudge_book *book, reljudge_rule rule, uint16_t kind);
__attribute__((warn_unused_result)) reljudge_sort reljudge_spot_sort(const reljudge_spot *spot);
__attribute__((warn_unused_result)) reljudge_room reljudge_room_for(const reljudge_work *work, const reljudge_spot *spot, reljudge_wide difference);

__attribute__((warn_unused_result)) bool reljudge_note(reljudge_work *work, const reljudge_difference *seen, bool wanted);
__attribute__((warn_unused_result)) bool reljudge_pair(reljudge_work *work, const reljudge_record *before, const reljudge_record *after);

#endif
