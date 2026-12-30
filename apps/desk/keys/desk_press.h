#ifndef APPS_DESK_KEYS_DESK_PRESS_H
#define APPS_DESK_KEYS_DESK_PRESS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef enum desk_app_mon_kind {
    DESK_MON_NONE = 0,
    DESK_MON_MOVE = 1,
    DESK_MON_BUTTON = 2,
    DESK_MON_KEY = 3,
    DESK_MON_SHOT = 4,
    DESK_MON_BLOB_KEY = 5,
    DESK_MON_RELEASE = 6
} desk_app_mon_kind;

typedef struct desk_app_mon_req {
    uint8_t kind;
    uint8_t button_or_pressed;
    uint16_t key_or_pad;
    uint32_t pos_x;
    uint32_t pos_y;
    uint32_t key_index;
    uint64_t request_id;
    uint8_t blob_hash[EV_BLOB_HASH_BYTES];
} desk_app_mon_req;

__attribute__((warn_unused_result)) bool desk_press_read(uint16_t kind, const unsigned char *payload, uint32_t len, desk_app_mon_req *out_req);

#endif
