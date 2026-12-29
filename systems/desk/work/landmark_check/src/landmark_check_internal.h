#ifndef SYSTEMS_DESK_WORK_LANDMARK_CHECK_SRC_LANDMARK_CHECK_INTERNAL_H
#define SYSTEMS_DESK_WORK_LANDMARK_CHECK_SRC_LANDMARK_CHECK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/landmark_check/landmark_check.h"

enum {
    LANDMARK_CHECK_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    LANDMARK_CHECK_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    LANDMARK_CHECK_SLOT_CONSOLE_UNLOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

enum {
    LANDMARK_CHECK_REQUEST_IGNORE = 0,
    LANDMARK_CHECK_REQUEST_FAIL = 1,
    LANDMARK_CHECK_REQUEST_FRAME = 2,
    LANDMARK_CHECK_REQUEST_PENDING = 3
};

enum {
    LANDMARK_CHECK_PLAYBOOK_NONE = 0,
    LANDMARK_CHECK_PLAYBOOK_FRAME = 1,
    LANDMARK_CHECK_PLAYBOOK_DROP = 2
};

typedef struct landmark_check_scan {
    uint8_t valid;
    uint8_t has_landmark;
    uint8_t reserved[2];
} landmark_check_scan;

__attribute__((warn_unused_result)) const landmark_check_state *landmark_check_read_state(const ev_view *view);
__attribute__((warn_unused_result)) bool landmark_check_emit_checked(ev_out *out, const work_guest_landmark_checked *event);
__attribute__((warn_unused_result)) bool landmark_check_emit_screen_wanted(ev_out *out, const work_guest_screen_wanted *event);
__attribute__((warn_unused_result)) bool landmark_check_emit_verify_asked(ev_out *out, const work_verify_asked *event);
__attribute__((warn_unused_result)) bool landmark_check_request_frame(ev_out *out);
__attribute__((warn_unused_result)) bool landmark_check_request_verify(ev_out *out, const uint8_t frame_hash[WORK_HASH_BYTES]);
void landmark_check_wake_after_step(const landmark_check_state *state, ev_out *out);
void landmark_check_wake_after_tick(const ev_head *head, const clock_tick *event, ev_out *out);

__attribute__((warn_unused_result)) landmark_check_scan landmark_check_scan_playbook(const work_playbook_loaded *header, ev_bytes tail);
__attribute__((warn_unused_result)) const landmark_check_playbook *landmark_check_find_playbook(const landmark_check_state *state,
                                                           const uint8_t playbook_hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool landmark_check_playbook_insert(landmark_check_state *state, const work_playbook_loaded *event,
                                                                        const landmark_check_scan *scan);
__attribute__((warn_unused_result)) uint8_t landmark_check_request_action(const landmark_check_state *state,
                                                                          const work_guest_landmark_wanted *event);
__attribute__((warn_unused_result)) uint8_t landmark_check_playbook_action(const landmark_check_state *state,
                                                                           const work_playbook_loaded *event, const landmark_check_scan *scan);
void landmark_check_set_request(landmark_check_state *state, uint8_t phase,
                                const work_guest_landmark_wanted *event);
__attribute__((warn_unused_result)) uint32_t landmark_check_timeout_limit(const landmark_check_state *state);
__attribute__((warn_unused_result)) uint32_t landmark_check_clock_delta(uint8_t fresh, uint32_t missed);
__attribute__((warn_unused_result)) uint32_t landmark_check_add_ticks_sat(uint32_t base, uint32_t delta);
__attribute__((warn_unused_result)) bool landmark_check_reply_matches(const landmark_check_state *state, const work_verify_replied *event);
void landmark_check_clear_active(landmark_check_state *state);

void landmark_check_on_request(const ev_view *view, const ev_head *head,
                               const work_guest_landmark_wanted *event, ev_out *out);
void landmark_check_on_playbook(const ev_view *view, const ev_head *head,
                                const work_playbook_loaded *event, ev_out *out);
void landmark_check_on_screen_frame(const ev_view *view, const ev_head *head,
                                    const work_guest_screen_frame *event, ev_out *out);
void landmark_check_on_screen_refused(const ev_view *view, const ev_head *head,
                                      const work_guest_screen_refused *event, ev_out *out);
void landmark_check_on_verify_replied(const ev_view *view, const ev_head *head,
                                      const work_verify_replied *event, ev_out *out);
void landmark_check_on_clock_tick(const ev_view *view, const ev_head *head,
                                  const clock_tick *event, ev_out *out);
void landmark_check_on_tick(const ev_view *view, const ev_head *head,
                            const work_tick *event, ev_out *out);

void landmark_check_evt_on_playbook(landmark_check_state *state, const ev_head *head,
                                      const work_playbook_loaded *event, ev_bytes tail);
void landmark_check_evt_on_request(landmark_check_state *state, const ev_head *head,
                                     const work_guest_landmark_wanted *event);
void landmark_check_evt_on_screen_frame(landmark_check_state *state, const ev_head *head,
                                          const work_guest_screen_frame *event);
void landmark_check_evt_on_screen_refused(landmark_check_state *state, const ev_head *head,
                                            const work_guest_screen_refused *event);
void landmark_check_evt_on_verify_replied(landmark_check_state *state, const ev_head *head,
                                            const work_verify_replied *event);
void landmark_check_evt_on_timeout_set(landmark_check_state *state, const ev_head *head,
                                         const work_verify_timeout_set *event);
void landmark_check_evt_on_run_started(landmark_check_state *state, const ev_head *head,
                                         const work_run_started *event);
void landmark_check_evt_on_run_ended(landmark_check_state *state, const ev_head *head,
                                       const work_run_ended *event);
void landmark_check_evt_on_console_locked(landmark_check_state *state, const ev_head *head,
                                            const work_guest_console_locked *event);
void landmark_check_evt_on_console_unlocked(landmark_check_state *state, const ev_head *head,
                                              const guest_console_unlocked *event);
void landmark_check_evt_on_clock_tick(landmark_check_state *state, const ev_head *head,
                                        const clock_tick *event);
void landmark_check_evt_on_clock_wake(landmark_check_state *state, const ev_head *head,
                                        const clock_wake *event);
void landmark_check_evt_on_tick(landmark_check_state *state, const ev_head *head,
                                  const work_tick *event);
void landmark_check_evt_on_started(landmark_check_state *state, const ev_head *head,
                                     const ev_started *event);

#endif
