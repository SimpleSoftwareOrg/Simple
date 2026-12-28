#ifndef SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_PICTURE_H
#define SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_PICTURE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CHANNELS_PICTURE_WANTED = 2 * EV_SCOPE_KINDS + 36,
    CHANNELS_PICTURE_SAID = 2 * EV_SCOPE_KINDS + 37,
    CHANNELS_PICTURE_WANTED_BYTES = 32,
    CHANNELS_PICTURE_SAID_BYTES = 24,
    CHANNELS_SERVICE_PICTURE = 7,
    CHANNELS_OP_PICTURE = 17
};

enum {
    CHANNELS_PICTURE_SAME = 1,
    CHANNELS_PICTURE_REPLACED = 2,
    CHANNELS_PICTURE_MISSING = 3,
    CHANNELS_PICTURE_SILENT = 4
};

typedef struct channels_picture_wanted {
    uint8_t pub_id[16];
    int64_t since_utc;
    uint8_t channel;
    uint8_t reserved[7];
} channels_picture_wanted;

typedef struct channels_picture_said {
    uint8_t pub_id[16];
    uint8_t channel;
    uint8_t said;
    uint8_t reserved[6];
} channels_picture_said;

_Static_assert(sizeof(channels_picture_wanted) == CHANNELS_PICTURE_WANTED_BYTES, "a picture wanted event is 32 bytes");
_Static_assert(sizeof(channels_picture_said) == CHANNELS_PICTURE_SAID_BYTES, "a picture said event is 24 bytes");

extern const ev_entry channels_picture_wanted_entry;
extern const ev_entry channels_picture_said_entry;

#endif
