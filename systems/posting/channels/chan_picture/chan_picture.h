#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_PICTURE_CHAN_PICTURE_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_PICTURE_CHAN_PICTURE_H

#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

enum {
    CHAN_PICTURE_BUDGET_MS = 10000,
    CHAN_PICTURE_ANSWER_MAX = 16,
    CHAN_PICTURE_PATH_MAX = 2304,
    CHAN_PICTURE_DRIVER_TOO_LARGE = 4
};

typedef struct chan_picture_row {
    chan_sync_picture ask;
    int64_t since_utc;
    uint64_t go_seq;
    uint32_t call;
    uint8_t index;
    uint8_t count;
    uint8_t is_waiting;
    uint8_t reserved;
} chan_picture_row;

typedef struct chan_picture_state {
    chan_picture_row rows[CHANNELS_CHANNELS_MAX];
    uint32_t next_call;
    uint32_t wake_s;
} chan_picture_state;

typedef struct chan_picture_arg {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t channel;
    uint8_t index;
    uint8_t count;
    uint8_t reserved[OUTCALL_ARG_BYTES - CHANNELS_ID_BYTES - 3];
} chan_picture_arg;

typedef struct chan_picture_scratch {
    posting_content_view view;
    posting_picture_place place;
    char path[CHAN_PICTURE_PATH_MAX];
} chan_picture_scratch;

_Static_assert(sizeof(chan_picture_row) == 64, "chan_picture_row is 64 bytes");
_Static_assert(sizeof(chan_picture_state) == 1032, "chan_picture_state is 1032 bytes");
_Static_assert(sizeof(chan_picture_arg) == OUTCALL_ARG_BYTES, "a picture call carries 56 bytes");

_Static_assert((int)CHANNELS_PICTURE_SAME == (int)POSTING_PICTURE_SAID_SAME &&
                   (int)CHANNELS_PICTURE_REPLACED == (int)POSTING_PICTURE_SAID_REPLACED &&
                   (int)CHANNELS_PICTURE_MISSING == (int)POSTING_PICTURE_SAID_MISSING &&
                   (int)CHANNELS_PICTURE_SILENT == (int)POSTING_PICTURE_SAID_SILENT,
               "the event says what the judge says");

extern const ev_module chan_picture_module;

#endif
