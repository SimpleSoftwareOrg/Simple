#ifndef SYSTEMS_DESK_GUEST_CONSOLE_LOCK_SRC_CONSOLE_LOCK_GLUE_H
#define SYSTEMS_DESK_GUEST_CONSOLE_LOCK_SRC_CONSOLE_LOCK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/console_lock/console_lock.h"

__attribute__((warn_unused_result)) const console_lock_state *console_lock_read_state(const ev_view *view);

__attribute__((warn_unused_result)) bool console_lock_emit_locked(ev_out *out, const guest_console_locked *event);
__attribute__((warn_unused_result)) bool console_lock_emit_unlocked(ev_out *out, const guest_console_unlocked *event);
__attribute__((warn_unused_result)) bool console_lock_emit_landmark_wanted(ev_out *out, const guest_console_landmark_wanted *event);
__attribute__((warn_unused_result)) bool console_lock_emit_stop_requested(ev_out *out, const guest_console_stop_requested *event);

__attribute__((warn_unused_result)) uint32_t console_lock_site_count(const console_lock_state *state);
__attribute__((warn_unused_result)) uint32_t console_lock_probe_limit(const console_lock_state *state);
__attribute__((warn_unused_result)) uint32_t console_lock_rest_ticks(const console_lock_state *state);
__attribute__((warn_unused_result)) uint32_t console_lock_rest_after_tick(const console_lock_state *state, uint64_t advance);
__attribute__((warn_unused_result)) uint8_t console_lock_norm_probe(uint8_t raw_status);
__attribute__((warn_unused_result)) uint64_t console_lock_next_check_id(const console_lock_state *state);
__attribute__((warn_unused_result)) uint32_t console_lock_sat_add_u32(uint32_t left, uint64_t right);
__attribute__((warn_unused_result)) uint32_t console_lock_sat_sub_u32(uint32_t left, uint64_t right);
__attribute__((warn_unused_result)) uint64_t console_lock_sat_add_u64(uint64_t left, uint64_t right);
__attribute__((warn_unused_result)) uint32_t console_lock_find_site(const console_lock_state *state, uint16_t site_id);
__attribute__((warn_unused_result)) uint32_t console_lock_next_pending(const console_lock_state *state, uint16_t skip_site_id, bool skip_any);
void console_lock_reset_sites(console_lock_state *state);
__attribute__((warn_unused_result)) bool console_lock_takes_back(const guest_console_landmark_set *event);
void console_lock_forget_site(console_lock_state *state, uint16_t site_id);
__attribute__((warn_unused_result)) bool console_lock_settings_valid(const guest_console_settings_set *event);
__attribute__((warn_unused_result)) bool console_lock_check_matches(const console_lock_state *state, const guest_console_landmark_checked *event);
__attribute__((warn_unused_result)) bool console_lock_probe_free_fresh(const console_lock_state *state);

void console_lock_on_probed(const ev_view *view, const ev_head *head, const guest_console_probed *event, ev_out *out);
void console_lock_on_tick(const ev_view *view, const ev_head *head, const guest_console_tick *event, ev_out *out);
void console_lock_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void console_lock_on_settings_set(const ev_view *view, const ev_head *head, const guest_console_settings_set *event,
                                  ev_out *out);
void console_lock_on_landmark_set(const ev_view *view, const ev_head *head, const guest_console_landmark_set *event,
                                  ev_out *out);
void console_lock_on_landmark_checked(const ev_view *view, const ev_head *head,
                                      const guest_console_landmark_checked *event, ev_out *out);
void console_lock_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void console_lock_state_on_probed(console_lock_state *state, const ev_head *head, const guest_console_probed *event);
void console_lock_state_on_tick(console_lock_state *state, const ev_head *head, const guest_console_tick *event);
void console_lock_state_on_clock_tick(console_lock_state *state, const ev_head *head, const clock_tick *event);
void console_lock_state_on_clock_wake(console_lock_state *state, const ev_head *head, const clock_wake *event);
void console_lock_state_on_settings_set(console_lock_state *state, const ev_head *head,
                                        const guest_console_settings_set *event);
void console_lock_state_on_lm_set(console_lock_state *state, const ev_head *head,
                                  const guest_console_landmark_set *event);
void console_lock_state_on_lm_want(console_lock_state *state, const ev_head *head,
                                   const guest_console_landmark_wanted *event);
void console_lock_state_on_lm_check(console_lock_state *state, const ev_head *head,
                                    const guest_console_landmark_checked *event);
void console_lock_state_on_locked(console_lock_state *state, const ev_head *head, const guest_console_locked *event);
void console_lock_state_on_unlocked(console_lock_state *state, const ev_head *head,
                                    const guest_console_unlocked *event);
void console_lock_state_on_stop_requested(console_lock_state *state, const ev_head *head,
                                          const guest_console_stop_requested *event);
void console_lock_state_on_started(console_lock_state *state, const ev_head *head, const ev_started *event);

#endif
