#ifndef LIB_VIEW_SCREENDOC_KINDS_SCREENDOC_KINDS_H
#define LIB_VIEW_SCREENDOC_KINDS_SCREENDOC_KINDS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SCREENDOC_WORDS = 1,
    SCREENDOC_PICTURE = 2,
    SCREENDOC_ICON = 3,
    SCREENDOC_CHOICE = 4,
    SCREENDOC_CHILD = 5,
    SCREENDOC_CHILDREN = 6,
    SCREENDOC_PRESS = 7,
    SCREENDOC_NUMBER = 8,
    SCREENDOC_FLAG = 9,
    SCREENDOC_DAY = 10,
    SCREENDOC_SHOWN = 11,
    SCREENDOC_FIELD = 12,
    SCREENDOC_FAULT = 13,
    SCREENDOC_WRITTEN = 14,
    SCREENDOC_ROWS = 15,
    SCREENDOC_POINT = 16,
    SCREENDOC_AMOUNT = 17,
    SCREENDOC_STATE = 18
} screendoc_setting_kind;

typedef struct screendoc_setting {
    const char *name;
    const char *const *choices;
    uint8_t choice_count;
    uint8_t kind;
    bool needed;
    uint8_t least;
    uint8_t most;
    bool computed;
    bool bound;
    uint8_t reserved[1];
} screendoc_setting;

typedef struct screendoc_kind {
    const char *name;
    const char *catalog;
    const screendoc_setting *settings;
    uint32_t setting_count;
    uint8_t reserved[4];
} screendoc_kind;

extern const char screendoc_catalog[];
extern const screendoc_kind screendoc_kinds[];
extern const uint32_t screendoc_kind_count;
extern const char *const screendoc_icons[];
extern const uint32_t screendoc_icon_count;

#endif
