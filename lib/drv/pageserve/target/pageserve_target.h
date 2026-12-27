#ifndef LIB_DRV_PAGESERVE_TARGET_PAGESERVE_TARGET_H
#define LIB_DRV_PAGESERVE_TARGET_PAGESERVE_TARGET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/webhead/webhead.h"

enum {
    PAGESERVE_AT_BYTES = 128,
    PAGESERVE_HOLDS_BYTES = 128,
    PAGESERVE_TROUBLES = 8
};

typedef struct pageserve_target {
    size_t address_len;
    size_t from_len;
    size_t holds_len;
    uint16_t wide;
    uint8_t line;
    bool ground;
    bool emoji;
    uint8_t trouble_count;
    uint8_t troubles[PAGESERVE_TROUBLES];
    char address[PAGESERVE_AT_BYTES];
    char from[PAGESERVE_AT_BYTES];
    char holds[PAGESERVE_HOLDS_BYTES];
} pageserve_target;

__attribute__((warn_unused_result)) bool pageserve_target_read(webhead_bytes query, pageserve_target *target);

#endif
