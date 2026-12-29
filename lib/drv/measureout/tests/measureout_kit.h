#ifndef LIB_DRV_MEASUREOUT_TESTS_MEASUREOUT_KIT_H
#define LIB_DRV_MEASUREOUT_TESTS_MEASUREOUT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/measureout/measureout.h"

enum { MEASUREOUT_KIT_SOURCE = 7, MEASUREOUT_KIT_TIME_US = 5000, MEASUREOUT_KIT_SOURCE_FRAME = 84, MEASUREOUT_KIT_STEP_FRAME = 80 };

typedef struct measureout_kit {
    measureout out;
    bool is_there;
    uint64_t room;
    uint64_t lives;
    uint64_t said;
    uint64_t arrived;
    uint64_t dropped;
    uint32_t tries;
    uint32_t connections;
    uint32_t halves;
    uint32_t lost_records;
    uint32_t wrong;
    uint32_t refusals;
    uint32_t waits;
    bool has_source;
    uint32_t held;
    unsigned char piece[MEASUREFRAME_MOST_BYTES];
    char place[QMP_SOCKET_PATH_MAX + 1];
    unsigned char buffer[MEASUREOUT_BUFFER_BYTES];
} measureout_kit;

__attribute__((warn_unused_result)) measureout_settings measureout_kit_settings(measureout_kit *kit, uint32_t buffer_bytes);
__attribute__((warn_unused_result)) bool measureout_kit_open(measureout_kit *kit, uint32_t buffer_bytes);
void measureout_kit_begin(measureout_kit *kit);
void measureout_kit_take(measureout_kit *kit, const unsigned char *bytes, size_t len);
void measureout_kit_say(measureout_kit *kit, uint32_t count);
void measureout_kit_turn(measureout_kit *kit, uint64_t now_ms);
__attribute__((warn_unused_result)) bool measureout_kit_is_exact(const measureout_kit *kit);

#endif
