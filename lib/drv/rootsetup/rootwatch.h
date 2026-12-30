#ifndef LIB_DRV_ROOTSETUP_ROOTWATCH_H
#define LIB_DRV_ROOTSETUP_ROOTWATCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/reqtime/sums/timesums.h"
#include "lib/rt/evhost/evhost.h"

enum { ROOT_WATCH_BYTES = 128, ROOT_WATCH_ROOM_BYTES = 65536, ROOT_WATCH_ROOM_ALIGN = 16, ROOT_WATCH_EVERY_MS = 60000 };

typedef struct root_watch_look {
    const void *room;
    const void *state;
    const timesums *sums;
    core_str_t program;
    int64_t now_us;
    unsigned char *payload;
    uint32_t capacity;
    uint32_t length;
    uint16_t kind;
    bool sums_known;
    uint8_t reserved[5];
} root_watch_look;

typedef struct root_watch_plan {
    const char *selector;
    uint32_t state_bytes;
    uint32_t room_bytes;
    void (*piece)(void *room, const evhost *host, int64_t now_us);
    bool (*next)(root_watch_look *look);
} root_watch_plan;

#endif
