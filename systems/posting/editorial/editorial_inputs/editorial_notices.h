#ifndef SYSTEMS_POSTING_EDITORIAL_EDITORIAL_INPUTS_EDITORIAL_NOTICES_H
#define SYSTEMS_POSTING_EDITORIAL_EDITORIAL_INPUTS_EDITORIAL_NOTICES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/editorial_inputs/editorial_inputs.h"

enum {
    EDITORIAL_NOTICES_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 70,
    EDITORIAL_NOTICE_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 71,
    EDITORIAL_NOTICES_TOLD = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 72
};

enum {
    EDITORIAL_NOTICES_DAY_MINUTES = 1440,
    EDITORIAL_NOTICES_ROWS_MAX = 512,
    EDITORIAL_NOTICE_TEXT_MAX = 1200
};

enum {
    EDITORIAL_NOTICES_SET_BYTES = 24,
    EDITORIAL_NOTICE_WANTED_BYTES = 16,
    EDITORIAL_NOTICES_TOLD_BYTES = 8,
    EDITORIAL_NOTICES_ROW_BYTES = 40,
    EDITORIAL_NOTICES_TOLD_TAIL_MAX = 20480
};

typedef struct editorial_notices_set {
    int64_t chat_id;
    uint32_t person;
    uint16_t daily_min;
    uint16_t quiet_from_min;
    uint16_t quiet_to_min;
    uint8_t enabled;
    uint8_t reserved[5];
} editorial_notices_set;

typedef struct editorial_notice_wanted {
    uint32_t number;
    int32_t local_day;
    uint16_t alerts;
    uint16_t text_bytes;
    uint8_t is_daily;
    uint8_t is_first;
    uint8_t reserved[2];
} editorial_notice_wanted;

typedef struct editorial_notices_told {
    uint32_t number;
    uint16_t count;
    uint8_t reserved[2];
} editorial_notices_told;

typedef struct editorial_notices_row {
    uint8_t subject[EDITORIAL_ID_BYTES];
    int64_t opened_us;
    int64_t told_us;
    uint8_t kind;
    uint8_t reason;
    uint8_t reserved[6];
} editorial_notices_row;

__attribute__((warn_unused_result)) bool editorial_notices_chat_valid(int64_t chat_id);

_Static_assert(sizeof(editorial_notices_set) == EDITORIAL_NOTICES_SET_BYTES, "editorial.notices_set is 24 bytes");
_Static_assert(sizeof(editorial_notice_wanted) == EDITORIAL_NOTICE_WANTED_BYTES, "editorial.notice_wanted is 16 bytes");
_Static_assert(sizeof(editorial_notices_told) == EDITORIAL_NOTICES_TOLD_BYTES, "editorial.notices_told is 8 bytes");
_Static_assert(sizeof(editorial_notices_row) == EDITORIAL_NOTICES_ROW_BYTES, "an editorial.notices_told row is 40 bytes");
_Static_assert(EDITORIAL_NOTICES_TOLD_TAIL_MAX == EDITORIAL_NOTICES_ROWS_MAX * EDITORIAL_NOTICES_ROW_BYTES,
               "the tail of editorial.notices_told holds every row");

#endif
