#ifndef APPS_CLUB_FACE_KEYCARD_SRC_KEYCARD_INTERNAL_H
#define APPS_CLUB_FACE_KEYCARD_SRC_KEYCARD_INTERNAL_H

#include "apps/club/face/keycard/keycard.h"

enum {
    KEYCARD_KEY_ID = 1,
    KEYCARD_KEY_STORE,
    KEYCARD_KEY_LINKED,
    KEYCARD_KEY_FIRST,
    KEYCARD_KEY_WANTING,
    KEYCARD_KEY_WAITING,
    KEYCARD_KEY_MISSING,
    KEYCARD_KEY_UNUSABLE,
    KEYCARD_KEY_REFUSED,
    KEYCARD_KEY_THERE,
    KEYCARD_KEY_UNSEEN,
    KEYCARD_KEY_POSTS_WAIT,
    KEYCARD_KEY_OFF,
    KEYCARD_KEY_LATE,
    KEYCARD_KEY_LATE_UNIT,
    KEYCARD_KEY_STATE,
    KEYCARD_KEY_CHANNEL_STATE,
    KEYCARD_KEY_STAFF_STATE
};

typedef struct keycard_count {
    uint32_t wanting;
    uint32_t unusable;
    uint32_t refused;
    uint32_t there;
    uint32_t unseen;
    uint32_t first;
} keycard_count;

__attribute__((warn_unused_result)) bool keycard_wants(keycard_held held);
__attribute__((warn_unused_result)) keycard_count keycard_count_of(const keycard_ask *ask);

#endif
