#ifndef APPS_CLUB_APP_TESTS_CLUB_HAND_MATRIX_H
#define APPS_CLUB_APP_TESTS_CLUB_HAND_MATRIX_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_kit.h"

enum {
    HAND_MATRIX_CHANNEL = 10,
    HAND_MATRIX_EVENT_NUMBER = 1,
    HAND_MATRIX_TEXT_BYTES = 512,
    HAND_MATRIX_REPLY_BYTES = 2048,
    HAND_MATRIX_ALERT_BYTES = 512,
    HAND_MATRIX_ALERTS_MAX = 8,
    HAND_MATRIX_MISSED_S = 3600,
    HAND_MATRIX_PLAN_LEAD_S = 1800,
    HAND_MATRIX_LATE_STEP_S = 300,
    HAND_MATRIX_OVER_LATE_S = 4200,
    HAND_MATRIX_START_CLOSE_S = 3600,
    HAND_MATRIX_START_FAR_S = 14400,
    HAND_MATRIX_HOUR_S = 3600,
    HAND_MATRIX_TICK_S = 5,
    HAND_MATRIX_DUE_LEAD_S = 10,
    HAND_MATRIX_PAUSE_S = 900,
    HAND_MATRIX_SETTLE_S = 60,
    HAND_MATRIX_NAME_BYTES = 96
};

typedef enum hand_matrix_wait {
    HAND_WAIT_PLANNED = 0,
    HAND_WAIT_DUE_429,
    HAND_WAIT_DUE_OFF,
    HAND_WAIT_EDIT_429,
    HAND_WAIT_EDIT_OFF,
    HAND_WAIT_DELETE_429,
    HAND_WAIT_DELETE_OFF,
    HAND_WAIT_PLANNED_HAND,
    HAND_WAIT_WITHDRAWN_NEW,
    HAND_WAIT_WITHDRAWN_OLD,
    HAND_WAITS_COUNT
} hand_matrix_wait;

typedef enum hand_matrix_way {
    HAND_WAY_MANUAL = 0,
    HAND_WAY_DESK,
    HAND_WAY_DISABLED,
    HAND_WAY_SWITCH_OFF,
    HAND_WAY_PAUSE_429,
    HAND_WAY_KEY_GONE,
    HAND_WAYS_COUNT
} hand_matrix_way;

typedef enum hand_matrix_back {
    HAND_BACK_BEFORE_TICK = 0,
    HAND_BACK_AFTER_TICK,
    HAND_BACK_INSIDE_LATE,
    HAND_BACK_AFTER_LATE,
    HAND_BACK_AFTER_START,
    HAND_BACK_NEVER,
    HAND_BACKS_COUNT
} hand_matrix_back;

typedef enum hand_matrix_restart {
    HAND_RESTART_NONE = 0,
    HAND_RESTART_WHILE_AWAY,
    HAND_RESTART_AFTER_BACK
} hand_matrix_restart;

typedef enum hand_matrix_fault {
    HAND_FAULT_NONE = 0,
    HAND_FAULT_FALSE_PROMISE = 1,
    HAND_FAULT_SILENT_HOLD = 2,
    HAND_FAULT_TWO_ONLINE = 4,
    HAND_FAULT_CONTRADICTION = 8,
    HAND_FAULT_WITHDRAWN_SEND_WORD = 16,
    HAND_FAULT_WITHDRAWN_NO_DELETE = 32,
    HAND_FAULT_ALERT_STEP_FAILED = 64,
    HAND_FAULT_SETUP_FAILED = 128,
    HAND_FAULT_LEFT_WHILE_HELD = 256,
    HAND_FAULT_LEFT_AFTER_HAND = 512,
    HAND_FAULT_LEFT_AFTER_WITHDRAW = 1024,
    HAND_FAULT_SENT_TWICE = 2048
} hand_matrix_fault;

typedef struct hand_matrix_cell {
    hand_matrix_wait wait_kind;
    hand_matrix_way first_way;
    hand_matrix_way second_way;
    hand_matrix_back back_when;
    hand_matrix_restart restart_when;
    uint8_t pair_mode;
    uint8_t second_first;
    uint8_t verbose;
    uint8_t reserved;
} hand_matrix_cell;

typedef struct hand_matrix_world {
    char post_hex[CLUB_LIFE_POST_CHARS];
    char event_hex[CLUB_LIFE_POST_CHARS];
    int64_t due_utc;
    int64_t start_utc;
    uint32_t has_flags;
    uint32_t base_sends;
    uint32_t base_edits;
    uint32_t base_deletes;
    uint8_t is_withdrawn;
    uint8_t had_online;
    uint8_t is_edit;
    uint8_t is_delete;
    uint8_t back_done;
    uint8_t mode_now;
    uint8_t chan_enabled;
    uint8_t probe_num;
    uint8_t is_paused;
    uint8_t reserved[2];
} hand_matrix_world;

typedef struct hand_matrix_snap {
    char page_state[64];
    char page_leaves[64];
    char page_held[HAND_MATRIX_TEXT_BYTES];
    char row_held[HAND_MATRIX_TEXT_BYTES];
    char page_says[HAND_MATRIX_TEXT_BYTES];
    char page_warning[HAND_MATRIX_TEXT_BYTES];
    char row_list[32];
    char row_state[64];
    char row_more[HAND_MATRIX_TEXT_BYTES];
    char row_warning[HAND_MATRIX_TEXT_BYTES];
    char show_text[HAND_MATRIX_REPLY_BYTES];
    char where_text[HAND_MATRIX_REPLY_BYTES];
    char approve_text[HAND_MATRIX_TEXT_BYTES];
    char alerts_raw[HAND_MATRIX_REPLY_BYTES];
    char alert_lines[HAND_MATRIX_ALERTS_MAX][HAND_MATRIX_ALERT_BYTES];
    uint32_t alert_count;
    uint32_t sends;
    uint32_t edits;
    uint32_t deletes;
    uint32_t online_count;
    uint32_t row_count;
    uint8_t page_promise;
    uint8_t page_denies;
    uint8_t page_by_hand;
    uint8_t page_in_air;
    uint8_t show_promise;
    uint8_t show_denies;
    uint8_t where_promise;
    uint8_t where_denies;
    uint8_t alert_has_step;
    uint8_t approve_checked;
    uint8_t reserved[2];
} hand_matrix_snap;

typedef struct hand_matrix_tally {
    uint32_t played;
    uint32_t clean;
    uint32_t faulted;
    uint32_t known_matched;
    uint32_t unexpected;
} hand_matrix_tally;

typedef struct hand_matrix_known {
    hand_matrix_wait wait_kind;
    hand_matrix_way first_way;
    hand_matrix_way second_way;
    hand_matrix_back back_when;
    hand_matrix_restart restart_when;
    uint32_t faults;
    uint8_t pair_mode;
    uint8_t second_first;
    uint8_t reserved[2];
} hand_matrix_known;

__attribute__((warn_unused_result)) bool hand_matrix_prepare(const hand_matrix_cell *cell, hand_matrix_world *world);
__attribute__((warn_unused_result)) bool hand_matrix_take_way(hand_matrix_way way, hand_matrix_world *world);
__attribute__((warn_unused_result)) bool hand_matrix_give_way(hand_matrix_way way, hand_matrix_world *world);
__attribute__((warn_unused_result)) bool hand_matrix_wait_until_back(const hand_matrix_cell *cell, hand_matrix_world *world);
__attribute__((warn_unused_result)) bool hand_matrix_do_restart(hand_matrix_world *world);
__attribute__((warn_unused_result)) bool hand_matrix_pass(uint64_t seconds);

__attribute__((warn_unused_result)) bool hand_matrix_read_snap(const hand_matrix_world *world, hand_matrix_snap *snap);
void hand_matrix_probe_approve(const hand_matrix_world *world, hand_matrix_snap *snap);

void hand_matrix_left_mark_held(void);
__attribute__((warn_unused_result)) uint32_t hand_matrix_left_judge_held(const hand_matrix_cell *cell);
void hand_matrix_left_mark_back(const hand_matrix_cell *cell, const hand_matrix_world *world);
__attribute__((warn_unused_result)) uint32_t hand_matrix_left_judge(const hand_matrix_world *world);

__attribute__((warn_unused_result)) uint32_t hand_matrix_judge_moment(const hand_matrix_world *world, const hand_matrix_snap *before,
                                                                      const hand_matrix_snap *after, const char *moment);
__attribute__((warn_unused_result)) bool hand_matrix_follow_alert(const hand_matrix_world *world, hand_matrix_snap *snap,
                                                                  uint32_t *faults);
__attribute__((warn_unused_result)) uint32_t hand_matrix_run_cell(const hand_matrix_cell *cell, hand_matrix_tally *tally,
                                                                  const hand_matrix_known *known, uint32_t known_count);
void hand_matrix_print_summary(const char *label, const hand_matrix_tally *tally);
__attribute__((warn_unused_result)) const char *hand_matrix_wait_name(hand_matrix_wait wait_kind);
__attribute__((warn_unused_result)) const char *hand_matrix_way_name(hand_matrix_way way);
__attribute__((warn_unused_result)) const char *hand_matrix_back_name(hand_matrix_back back_when);
void hand_matrix_cell_name(const hand_matrix_cell *cell, char out[HAND_MATRIX_NAME_BYTES]);

#endif
