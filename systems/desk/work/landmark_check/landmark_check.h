#ifndef SYSTEMS_DESK_WORK_LANDMARK_CHECK_LANDMARK_CHECK_H
#define SYSTEMS_DESK_WORK_LANDMARK_CHECK_LANDMARK_CHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    LANDMARK_CHECK_PLAYBOOKS_MAX = 8,
    LANDMARK_CHECK_PHASE_IDLE = 0,
    LANDMARK_CHECK_PHASE_PENDING = 1,
    LANDMARK_CHECK_PHASE_FRAME = 2,
    LANDMARK_CHECK_PHASE_VERIFY = 3,
    LANDMARK_CHECK_TIMEOUT_DEFAULT_TICKS = WORK_VERIFY_TIMEOUT_DEFAULT_TICKS,
    LANDMARK_CHECK_TIMEOUT_MIN_TICKS = WORK_VERIFY_TIMEOUT_MIN_TICKS,
    LANDMARK_CHECK_TIMEOUT_MAX_TICKS = WORK_VERIFY_TIMEOUT_MAX_TICKS,
    LANDMARK_CHECK_FRAME_SHORT = 1
};

typedef struct landmark_check_playbook {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint8_t has_landmark;
    uint8_t used;
    uint8_t reserved[6];
} landmark_check_playbook;

typedef struct landmark_check_state {
    uint64_t check_id;
    uint32_t landmark_code;
    uint32_t verify_timeout_ticks;
    uint32_t verify_wait_ticks;
    uint32_t wake_s;
    uint32_t playbook_cursor;
    uint16_t site_id;
    uint8_t phase;
    uint8_t verify_timeout_set;
    uint8_t verify_wait_fresh;
    uint8_t run_active;
    uint8_t console_unlocked;
    uint8_t locked_blocked;
    uint8_t reserved[1];
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint8_t frame_hash[WORK_HASH_BYTES];
    landmark_check_playbook playbooks[LANDMARK_CHECK_PLAYBOOKS_MAX];
} landmark_check_state;

_Static_assert(sizeof(landmark_check_state) <= EV_MAX_STATE_BYTES,
               "landmark_check_state fits EV_MAX_STATE_BYTES");

__attribute__((warn_unused_result)) uint8_t landmark_check_phase(const landmark_check_state *state);
__attribute__((warn_unused_result)) uint64_t landmark_check_check_id(const landmark_check_state *state);
__attribute__((warn_unused_result)) uint16_t landmark_check_site_id(const landmark_check_state *state);
__attribute__((warn_unused_result)) bool landmark_check_run_active(const landmark_check_state *state);
__attribute__((warn_unused_result)) bool landmark_check_console_unlocked(const landmark_check_state *state);
__attribute__((warn_unused_result)) uint32_t landmark_check_timeout_ticks(const landmark_check_state *state);
__attribute__((warn_unused_result)) uint32_t landmark_check_wait_ticks(const landmark_check_state *state);
__attribute__((warn_unused_result)) bool landmark_check_playbook_known(const landmark_check_state *state,
                                                                       const uint8_t playbook_hash[WORK_HASH_BYTES]);

extern const ev_module landmark_check_module;

#endif
