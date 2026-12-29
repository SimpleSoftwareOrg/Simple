#ifndef LIB_IO_MARKPAGE_TESTS_MARKPAGE_KIT_H
#define LIB_IO_MARKPAGE_TESTS_MARKPAGE_KIT_H

#include "lib/io/markpage/markpage.h"

enum { MARKPAGE_KIT_SIDE = 2048, MARKPAGE_KIT_HEAD = 16, MARKPAGE_KIT_MOST = MARKPAGE_KIT_SIDE - MARKPAGE_KIT_HEAD };

typedef struct markpage_kit_note {
    const unsigned char *bytes;
    uint64_t number;
    uint32_t count;
} markpage_kit_note;

void markpage_kit_fill(unsigned char *bytes, uint32_t first, uint32_t count);
void markpage_kit_place(unsigned char *memory, uint32_t side, const markpage_kit_note *note);
__attribute__((warn_unused_result)) markpage_kit_note markpage_kit_judge(const unsigned char *memory);

#endif
