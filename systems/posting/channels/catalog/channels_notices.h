#ifndef SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_NOTICES_H
#define SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_NOTICES_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CHANNELS_NOTICE_ENDED = 2 * EV_SCOPE_KINDS + 35,
    CHANNELS_NOTICE_ENDED_BYTES = 24,
    CHANNELS_SERVICE_NOTICE = 6,
    CHANNELS_OP_NOTICE = 16
};

enum {
    CHANNELS_NOTICE_ARRIVED = 1,
    CHANNELS_NOTICE_NOT_SENT = 2,
    CHANNELS_NOTICE_UNSURE = 3
};

enum {
    CHANNELS_NOTICE_WHY_NONE = 0,
    CHANNELS_NOTICE_WHY_OFF = 1,
    CHANNELS_NOTICE_WHY_LATE = 2,
    CHANNELS_NOTICE_WHY_TEXT = 3,
    CHANNELS_NOTICE_WHY_BUSY = 4,
    CHANNELS_NOTICE_WHY_NO_KEY = 5,
    CHANNELS_NOTICE_WHY_KEY = 6,
    CHANNELS_NOTICE_WHY_CHAT = 7,
    CHANNELS_NOTICE_WHY_TOO_MANY = 8,
    CHANNELS_NOTICE_WHY_REFUSED = 9,
    CHANNELS_NOTICE_WHY_NOT_REACHED = 10,
    CHANNELS_NOTICE_WHY_NO_ANSWER = 11,
    CHANNELS_NOTICE_WHY_UNREADABLE = 12,
    CHANNELS_NOTICE_WHY_OTHER_CHAT = 13,
    CHANNELS_NOTICE_WHY_NOT_A_GROUP = 14,
    CHANNELS_NOTICE_WHY_MOVED = 15,
    CHANNELS_NOTICE_WHY_KEY_WAITS = 16,
    CHANNELS_NOTICE_WHY_MAX = 16
};

typedef struct channels_notice_ended {
    int64_t new_chat_id;
    uint32_t number;
    uint16_t http_status;
    uint8_t result;
    uint8_t why;
    uint8_t stopped;
    uint8_t reserved[7];
} channels_notice_ended;

_Static_assert(sizeof(channels_notice_ended) == CHANNELS_NOTICE_ENDED_BYTES, "a notice ended event is 24 bytes");

extern const ev_entry channels_notice_ended_entry;

#endif
