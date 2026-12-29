#ifndef SYSTEMS_POSTING_SHARED_POSTING_PICTURE_ASK_POSTING_PICTURE_ASK_H
#define SYSTEMS_POSTING_SHARED_POSTING_PICTURE_ASK_POSTING_PICTURE_ASK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { POSTING_PICTURE_ASK_DATE_BYTES = 29, POSTING_PICTURE_ASK_HOST_MAX = 253, POSTING_PICTURE_ASK_PATH_MAX = 1024 };

typedef enum posting_picture_said {
    POSTING_PICTURE_SAID_NONE = 0,
    POSTING_PICTURE_SAID_SAME = 1,
    POSTING_PICTURE_SAID_REPLACED = 2,
    POSTING_PICTURE_SAID_MISSING = 3,
    POSTING_PICTURE_SAID_SILENT = 4
} posting_picture_said;

typedef struct posting_picture_place {
    core_str_t host;
    uint32_t path_bytes;
    char path[POSTING_PICTURE_ASK_PATH_MAX];
    uint8_t reserved[4];
} posting_picture_place;

__attribute__((warn_unused_result)) bool posting_picture_ask_date(int64_t utc_s, char out[POSTING_PICTURE_ASK_DATE_BYTES]);
__attribute__((warn_unused_result)) bool posting_picture_ask_place(core_str_t url, uint64_t once, posting_picture_place *out);
__attribute__((warn_unused_result)) posting_picture_said posting_picture_ask_judge(bool is_answered, uint16_t status);

#endif
