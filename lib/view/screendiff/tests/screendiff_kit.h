#ifndef LIB_VIEW_SCREENDIFF_TESTS_SCREENDIFF_KIT_H
#define LIB_VIEW_SCREENDIFF_TESTS_SCREENDIFF_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/screendiff/screendiff.h"

typedef struct screendiff_kit_case {
    const char *before;
    const char *after;
    const char *told;
} screendiff_kit_case;

typedef struct screendiff_kit_whole {
    const char *head;
    const char *tail;
    bool page;
    uint8_t reserved[7];
} screendiff_kit_whole;

extern screendiff screendiff_kit_found;

__attribute__((warn_unused_result)) const char *screendiff_kit_told(bool page, const char *before, const char *after);
__attribute__((warn_unused_result)) const char *screendiff_kit_member(const screendiff_kit_whole *whole, const char *before, const char *after);

#endif
