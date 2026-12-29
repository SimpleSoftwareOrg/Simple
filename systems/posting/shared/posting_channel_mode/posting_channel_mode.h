#ifndef SYSTEMS_POSTING_SHARED_POSTING_CHANNEL_MODE_POSTING_CHANNEL_MODE_H
#define SYSTEMS_POSTING_SHARED_POSTING_CHANNEL_MODE_POSTING_CHANNEL_MODE_H

#include <stdbool.h>
#include <stdint.h>

enum { POSTING_CHANNEL_MODE_API = 1, POSTING_CHANNEL_MODE_MANUAL = 2, POSTING_CHANNEL_MODE_DESK = 3 };

typedef enum posting_channel_mode_side {
    POSTING_CHANNEL_MODE_NO_SIDE = 0,
    POSTING_CHANNEL_MODE_SETTING = 1,
    POSTING_CHANNEL_MODE_DESCRIPTOR = 2
} posting_channel_mode_side;

typedef struct posting_channel_mode_change {
    int64_t now_utc;
    uint8_t was;
    uint8_t now;
    uint8_t reserved[6];
} posting_channel_mode_change;

__attribute__((warn_unused_result)) uint8_t posting_channel_mode_by_setting(uint8_t said, uint8_t mode);
__attribute__((warn_unused_result)) uint8_t posting_channel_mode_by_descriptor(uint8_t said, uint8_t mode);
__attribute__((warn_unused_result)) uint8_t posting_channel_mode_of(uint8_t said);
__attribute__((warn_unused_result)) uint8_t posting_channel_mode_service(uint8_t last, uint8_t mode, uint8_t named);
__attribute__((warn_unused_result)) posting_channel_mode_side posting_channel_mode_held_by(uint8_t said);
__attribute__((warn_unused_result)) bool posting_channel_mode_hands_over(uint8_t mode);
__attribute__((warn_unused_result)) bool posting_channel_mode_keeps_back(const posting_channel_mode_change *change, int64_t due_utc);

#endif
