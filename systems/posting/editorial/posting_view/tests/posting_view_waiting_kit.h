#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_WAITING_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_WAITING_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum {
    POSTING_VIEW_WAIT_KIT_NOW = 1800000000,
    POSTING_VIEW_WAIT_KIT_DAY = 86400
};

typedef enum posting_view_wait_kit_stop {
    POSTING_VIEW_WAIT_KIT_STOP_HALTED = 0,
    POSTING_VIEW_WAIT_KIT_STOP_REFRESH = 1,
    POSTING_VIEW_WAIT_KIT_STOP_OFF = 2,
    POSTING_VIEW_WAIT_KIT_STOP_PAUSED = 3,
    POSTING_VIEW_WAIT_KIT_STOP_QUEUED = 4,
    POSTING_VIEW_WAIT_KIT_STOP_DISABLED = 5
} posting_view_wait_kit_stop;

typedef enum posting_view_wait_kit_leave {
    POSTING_VIEW_WAIT_KIT_LEAVE_OFF = 0,
    POSTING_VIEW_WAIT_KIT_LEAVE_HALTED = 1,
    POSTING_VIEW_WAIT_KIT_LEAVE_PAUSED = 2,
    POSTING_VIEW_WAIT_KIT_LEAVE_DISABLED = 3
} posting_view_wait_kit_leave;

typedef enum posting_view_wait_kit_plan {
    POSTING_VIEW_WAIT_KIT_PLAN_TIME = 0,
    POSTING_VIEW_WAIT_KIT_PLAN_HELD = 1,
    POSTING_VIEW_WAIT_KIT_PLAN_WHOLE_WEEK = 2,
    POSTING_VIEW_WAIT_KIT_PLAN_RHYTHM = 3,
    POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME = 4
} posting_view_wait_kit_plan;

__attribute__((warn_unused_result)) bool posting_view_wait_kit_open(posting_view_bench *bench);
void posting_view_wait_kit_again(posting_view_bench *bench);
__attribute__((warn_unused_result)) bool posting_view_wait_kit_render(posting_view_bench *bench, uint32_t offset, uint16_t limit);
void posting_view_wait_kit_event(uint32_t num, int64_t start_after_s, const char *title);
void posting_view_wait_kit_channel(uint8_t channel, const char *name, uint8_t service, uint8_t image_min);
void posting_view_wait_kit_post(uint32_t num, uint8_t channel, uint8_t state, int64_t start_after_s);
void posting_view_wait_kit_pub(uint32_t num, uint8_t channel, uint8_t state, uint8_t reason);
void posting_view_wait_kit_pub_text(uint32_t slot, const char *text);
void posting_view_wait_kit_alert(uint32_t num, uint8_t kind, uint8_t channel, uint8_t reason);
void posting_view_wait_kit_text_row(uint32_t num, uint8_t group);
void posting_view_wait_kit_state_row(uint32_t num, uint8_t group);
void posting_view_wait_kit_seed_stopped(uint32_t num, posting_view_wait_kit_stop kind);
void posting_view_wait_kit_seed_leaving(uint32_t num, posting_view_wait_kit_leave kind);
void posting_view_wait_kit_seed_nowhere(uint32_t num, bool is_stale);
void posting_view_wait_kit_seed_held_back(uint32_t num);
void posting_view_wait_kit_seed_plan(posting_view_wait_kit_plan kind);
void posting_view_wait_kit_seed_side_note(uint32_t num, uint8_t channel);
void posting_view_wait_kit_seed_missed_limit(uint32_t limit_s);
void posting_view_wait_kit_fill_quiet(posting_view_buf *buf, bool with_stopped);

#endif
