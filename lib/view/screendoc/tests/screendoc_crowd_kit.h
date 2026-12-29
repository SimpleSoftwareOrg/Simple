#ifndef LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_CROWD_KIT_H
#define LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_CROWD_KIT_H

#include <stdint.h>

typedef struct screendoc_kit_crowded {
    const char *source;
    const char *setting;
    uint32_t beside;
    uint8_t reserved[4];
} screendoc_kit_crowded;

__attribute__((warn_unused_result)) const char *screendoc_kit_crowd(const screendoc_kit_crowded *one);

#endif
