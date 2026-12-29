#ifndef APPS_CLUB_FACE_KEYCARD_SRC_KEYCARD_INTERNAL_H
#define APPS_CLUB_FACE_KEYCARD_SRC_KEYCARD_INTERNAL_H

#include "apps/club/face/keycard/keycard.h"
#include "lib/base/core/buf.h"

enum {
    KEYCARD_KEY_ID = 1,
    KEYCARD_KEY_TITLE = 2,
    KEYCARD_KEY_TEXT = 3,
    KEYCARD_KEY_GO = 4,
    KEYCARD_KEY_ADD = 5,
    KEYCARD_KEY_ADD_SECOND = 6,
    KEYCARD_KEY_ADD_THIRD = 7,
    KEYCARD_KEY_LINE = KEYCARD_KEY_ADD + KEYCARD_KEYS,
    KEYCARD_TEXT_BYTES = 256
};

typedef struct keycard_name {
    const char *row;
    const char *sentence;
} keycard_name;

typedef struct keycard_count {
    uint32_t wanting;
    uint32_t unusable;
    uint32_t refused;
    uint32_t there;
    uint32_t first;
} keycard_count;

extern const keycard_name keycard_names[KEYCARD_KEYS];
extern const uint32_t keycard_order[KEYCARD_KEYS];

__attribute__((warn_unused_result)) bool keycard_wants(keycard_held held);
__attribute__((warn_unused_result)) keycard_count keycard_count_of(const keycard_ask *ask);
void keycard_title(const keycard_ask *ask, keycard_count count, core_buf_t *out);
__attribute__((warn_unused_result)) const char *keycard_shut_words(const keycard_ask *ask);
void keycard_sentence(const keycard_ask *ask, keycard_count count, core_buf_t *out);

#endif
