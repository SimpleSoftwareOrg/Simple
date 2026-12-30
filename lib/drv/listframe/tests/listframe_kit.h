#ifndef LIB_DRV_LISTFRAME_TESTS_LISTFRAME_KIT_H
#define LIB_DRV_LISTFRAME_TESTS_LISTFRAME_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/listframe/listframe.h"

enum { LISTFRAME_KIT_KINDS = 9, LISTFRAME_KIT_ROOM = 4200, LISTFRAME_KIT_SUM_PLACE = 8, LISTFRAME_KIT_STEPS = 4 };

typedef enum listframe_kit_size { LISTFRAME_KIT_SAMPLE = 0, LISTFRAME_KIT_LEAST, LISTFRAME_KIT_MOST, LISTFRAME_KIT_SIZES } listframe_kit_size;

typedef struct listframe_kit_step {
    uint32_t place;
    uint32_t width;
    uint64_t value;
} listframe_kit_step;

typedef struct listframe_kit_change {
    listframe_kind kind;
    uint32_t bytes;
    listframe_kit_step steps[LISTFRAME_KIT_STEPS];
} listframe_kit_change;

__attribute__((warn_unused_result)) listframe_kind listframe_kit_kind(uint32_t index);
__attribute__((warn_unused_result)) const listframe *listframe_kit_frame(listframe_kit_size size, listframe_kind kind);
__attribute__((warn_unused_result)) uint32_t listframe_kit_put(unsigned char *frame, listframe_kit_size size, listframe_kind kind);
void listframe_kit_poke(unsigned char *frame, uint32_t place, uint64_t value, uint32_t width);
__attribute__((warn_unused_result)) uint64_t listframe_kit_peek(const unsigned char *frame, uint32_t place, uint32_t width);
void listframe_kit_seal(unsigned char *frame, uint32_t length);
__attribute__((warn_unused_result)) uint32_t listframe_kit_change_put(unsigned char *frame, listframe_kit_size size, const listframe_kit_change *change);
__attribute__((warn_unused_result)) bool listframe_kit_same(const listframe *left, const listframe *right);
__attribute__((warn_unused_result)) bool listframe_kit_zeros(const listframe *frame);

#endif
