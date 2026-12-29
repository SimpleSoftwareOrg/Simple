#ifndef LIB_FMT_APPWIRE_SRC_APPWIRE_INTERNAL_H
#define LIB_FMT_APPWIRE_SRC_APPWIRE_INTERNAL_H

#include "lib/fmt/appwire/appwire.h"

typedef enum appwire_slot {
    SLOT_NONE = 0,
    SLOT_NUMBER,
    SLOT_SECONDS,
    SLOT_TIME,
    SLOT_STEP,
    SLOT_LOOKS,
    SLOT_USER,
    SLOT_COUNT,
    SLOT_WORD,
    SLOT_PLACE,
    SLOT_FILE,
    SLOT_TEXT,
    SLOT_SAY,
    SLOT_OUT,
    SLOT_KINDS
} appwire_slot;

enum { APPWIRE_SLOTS = 4 };

typedef struct appwire_row {
    const char *word;
    appwire_slot slots[APPWIRE_SLOTS];
} appwire_row;

extern const appwire_row appwire_rows[APPWIRE_KINDS];

__attribute__((warn_unused_result)) bool appwire_same(core_str_t text, const char *word);
__attribute__((warn_unused_result)) appwire_reason appwire_take(appwire_slot slot, core_str_t piece, appwire_line *line);

#endif
