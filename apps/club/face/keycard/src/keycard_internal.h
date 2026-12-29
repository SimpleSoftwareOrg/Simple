#ifndef APPS_CLUB_FACE_KEYCARD_SRC_KEYCARD_INTERNAL_H
#define APPS_CLUB_FACE_KEYCARD_SRC_KEYCARD_INTERNAL_H

#include "apps/club/face/keycard/keycard.h"
#include "lib/base/core/buf.h"

enum {
    KEYCARD_KEY_ID = 1,
    KEYCARD_KEY_TITLE = 2,
    KEYCARD_KEY_TEXT = 3,
    KEYCARD_KEY_NAME = 2,
    KEYCARD_KEY_WANTS = 3,
    KEYCARD_KEY_WAY = 4,
    KEYCARD_KEY_LABEL = 2,
    KEYCARD_KEY_LINE = 2,
    KEYCARD_TEXT_BYTES = 160
};

typedef struct keycard_name {
    const char *row;
    const char *sentence;
} keycard_name;

typedef struct keycard_count {
    uint32_t wanting;
    uint32_t unusable;
    uint32_t refused;
    uint32_t unknown;
    uint32_t first;
} keycard_count;

extern const keycard_name keycard_names[KEYCARD_KEYS];
extern const uint32_t keycard_order[KEYCARD_KEYS];

keycard_count keycard_count_of(const keycard_ask *ask);
void keycard_title(const keycard_ask *ask, keycard_count count, core_buf_t *out);
void keycard_sentence(const keycard_ask *ask, keycard_count count, core_buf_t *out);

#endif
