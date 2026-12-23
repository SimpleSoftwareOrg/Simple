#ifndef SYSTEMS_POSTING_EDITORIAL_EDITORIAL_FOLLOW_EDITORIAL_FOLLOW_H
#define SYSTEMS_POSTING_EDITORIAL_EDITORIAL_FOLLOW_EDITORIAL_FOLLOW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    EDITORIAL_FOLLOW_SCOPE = 1,
    EDITORIAL_FOLLOW_ID_BYTES = 16,
    EDITORIAL_FOLLOW_CHANNELS_MAX = 16
};

enum {
    EDITORIAL_PUB_FOLLOW_OP = EDITORIAL_FOLLOW_SCOPE * EV_SCOPE_KINDS + 63,
    EDITORIAL_PUB_FOLLOW_ALERT = EDITORIAL_FOLLOW_SCOPE * EV_SCOPE_KINDS + 64,
    EDITORIAL_PUB_FOLLOW_CLOSED = EDITORIAL_FOLLOW_SCOPE * EV_SCOPE_KINDS + 65
};

enum {
    EDITORIAL_PUB_FOLLOW_OP_BYTES = 64,
    EDITORIAL_PUB_FOLLOW_ALERT_BYTES = 56,
    EDITORIAL_PUB_FOLLOW_CLOSED_BYTES = 40,
    EDITORIAL_PUB_FOLLOW_REMOTE_MAX = 128
};

enum {
    EDITORIAL_FOLLOW_ALERT_CHANGED = 1,
    EDITORIAL_FOLLOW_ALERT_REMOVED = 2,
    EDITORIAL_FOLLOW_ALERT_CANCELLED = 3,
    EDITORIAL_FOLLOW_ALERT_HIDDEN = 4,
    EDITORIAL_FOLLOW_ALERT_PERSON = 5,
    EDITORIAL_FOLLOW_ALERT_FAILED = 6,
    EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED = 7,
    EDITORIAL_FOLLOW_ALERT_PLACE_MOVED = 8,
    EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE = 9,
    EDITORIAL_FOLLOW_ALERT_POSSIBLE = 10,
    EDITORIAL_FOLLOW_ALERT_MAX = 10
};

enum {
    EDITORIAL_FOLLOW_CLOSED_SUPERSEDED = 1,
    EDITORIAL_FOLLOW_CLOSED_WITHDRAWN = 2,
    EDITORIAL_FOLLOW_CLOSED_NOT_THIS = 3,
    EDITORIAL_FOLLOW_CLOSED_TEXT_FITS = 4,
    EDITORIAL_FOLLOW_CLOSED_MAX = 4
};

enum {
    EDITORIAL_FOLLOW_OP_EDIT = 2,
    EDITORIAL_FOLLOW_OP_DELETE = 3
};

typedef struct editorial_pub_follow_op {
    uint8_t pub_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint8_t old_pub_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint8_t post_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint32_t revision;
    uint8_t operation;
    uint8_t channel;
    uint16_t remote_id_bytes;
    uint8_t reserved[8];
} editorial_pub_follow_op;

typedef struct editorial_pub_follow_alert {
    uint8_t pub_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint8_t post_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint8_t event_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint32_t revision;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[2];
} editorial_pub_follow_alert;

typedef struct editorial_pub_follow_closed {
    uint8_t pub_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint8_t post_id[EDITORIAL_FOLLOW_ID_BYTES];
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[6];
} editorial_pub_follow_closed;

_Static_assert(sizeof(editorial_pub_follow_op) == EDITORIAL_PUB_FOLLOW_OP_BYTES, "editorial.pub_follow_op is 64 bytes");
_Static_assert(sizeof(editorial_pub_follow_alert) == EDITORIAL_PUB_FOLLOW_ALERT_BYTES, "alert is 56 bytes");
_Static_assert(sizeof(editorial_pub_follow_closed) == EDITORIAL_PUB_FOLLOW_CLOSED_BYTES, "closed is 40 bytes");

bool editorial_pub_follow_op_valid(const editorial_pub_follow_op *event, uint32_t record_bytes, const void *tail,
                                   uint32_t tail_bytes);

#endif
