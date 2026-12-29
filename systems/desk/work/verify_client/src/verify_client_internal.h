#ifndef SYSTEMS_DESK_WORK_VERIFY_CLIENT_SRC_VERIFY_CLIENT_INTERNAL_H
#define SYSTEMS_DESK_WORK_VERIFY_CLIENT_SRC_VERIFY_CLIENT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/verify_client/verify_client.h"
#include "systems/desk/work/verify_client_rules/verify_client_rules.h"

enum {
    VERIFY_CLIENT_SLOT_CONSOLE_UNLOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0
};

typedef struct verify_client_build_room {
    verify_client_build_output built;
    unsigned char question[VERIFY_CLIENT_QUESTION_MAX];
    unsigned char scratch[VERIFY_CLIENT_BUILD_SCRATCH];
    unsigned char tail[VERIFY_CLIENT_TAIL_MAX];
} verify_client_build_room;

typedef struct verify_client_local_target {
    uint16_t position;
    uint16_t screen_step;
    uint8_t question_kind;
    uint8_t reserved;
} verify_client_local_target;

_Static_assert(sizeof(verify_client_build_room) <= VERIFY_CLIENT_SCRATCH_BYTES, "build room fits the scratch budget");

__attribute__((warn_unused_result)) const verify_client_state *verify_client_read_state(const ev_view *view);
void verify_client_item_label(verify_client_item *item, const char *label, uint8_t label_len);
void verify_client_item_from_asked(verify_client_state *state, const work_verify_asked *event,
                                   const work_control_check *record);
__attribute__((warn_unused_result)) uint16_t verify_client_slot_free(const verify_client_state *state);
__attribute__((warn_unused_result)) uint16_t verify_client_slot_unassigned(const verify_client_state *state);
__attribute__((warn_unused_result)) uint16_t verify_client_slot_call(const verify_client_state *state, uint32_t call);
__attribute__((warn_unused_result)) uint16_t verify_client_slot_go(const verify_client_state *state, uint64_t go_seq);

__attribute__((warn_unused_result)) bool verify_client_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) bool verify_client_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *verify_client_emit_request_blobs(ev_out *out, const outcall_request_blobs *event,
                                                                                    uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool verify_client_emit_replied(ev_out *out, const work_verify_replied *event);
__attribute__((warn_unused_result)) bool verify_client_emit_usage(ev_out *out, const work_verify_usage *event);
__attribute__((warn_unused_result)) bool verify_client_emit_framecheck_wanted(ev_out *out, const framecheck_wanted *event);

__attribute__((warn_unused_result)) bool verify_client_local_match(const verify_client_state *state, const work_verify_asked *event,
                                                                   uint16_t *out_position);
__attribute__((warn_unused_result)) bool verify_client_landmark_match(const verify_client_state *state, const work_verify_asked *event,
                                                                      uint16_t *out_screen_step, uint16_t *out_position);
__attribute__((warn_unused_result)) bool verify_client_local_path(const verify_client_state *state, const work_verify_asked *event,
                                                                  verify_client_local_target *out_target);
__attribute__((warn_unused_result)) bool verify_client_local_next(const verify_client_state *state, uint16_t *out_position);
void verify_client_local_count_asked(verify_client_state *state);
void verify_client_local_count_matched(verify_client_state *state);
void verify_client_local_count_model(verify_client_state *state);
void verify_client_local_count_no(verify_client_state *state);
void verify_client_local_fold_ask(verify_client_state *state, const work_verify_asked *event,
                                  const verify_client_local_target *target);
__attribute__((warn_unused_result)) bool verify_client_local_emit_ask(const verify_client_state *state, const work_verify_asked *event,
                                                                      uint16_t position, ev_out *out);
void verify_client_local_emit_model(const verify_client_state *state, const ev_view *view,
                                    const uint8_t *frame_hash, ev_out *out);
void verify_client_local_emit_model_pending(const verify_client_state *state, ev_out *out);
void verify_client_local_to_item(verify_client_state *state);
void verify_client_local_emit_replied(const verify_client_pending *pending, uint8_t answer, ev_out *out);
__attribute__((warn_unused_result)) const work_control_check *verify_client_control_record(const verify_client_state *state,
                                                                                           const work_verify_asked *event);
void verify_client_control_on_ask(const verify_client_state *state, const ev_view *view,
                                  const work_verify_asked *event, ev_out *out);
void verify_client_control_on_done(const verify_client_state *state, const framecheck_done *event, ev_out *out);
void verify_client_control_fold_ask(verify_client_state *state, const work_verify_asked *event);
void verify_client_control_fold_done(verify_client_state *state, const framecheck_done *event);
void verify_client_state_on_control_checks(verify_client_state *state, const ev_head *head,
                                           const work_control_checks_loaded *event, ev_bytes tail);

void verify_client_on_ask(const ev_view *view, const ev_head *head, const work_verify_asked *event, ev_out *out);
void verify_client_on_preview_ask(const ev_view *view, const ev_head *head,
                                  const work_preview_asked *event, ev_out *out);
void verify_client_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void verify_client_on_answered(const ev_view *view, const ev_head *head,
                               const outcall_answered_blobs *event, ev_out *out);
void verify_client_on_framecheck_done(const ev_view *view, const ev_head *head,
                                      const framecheck_done *event, ev_out *out);

void verify_client_state_on_verify_asked(verify_client_state *state, const ev_head *head,
                                         const work_verify_asked *event);
void verify_client_state_on_preview_asked(verify_client_state *state, const ev_head *head,
                                          const work_preview_asked *event);
void verify_client_state_on_timeout_set(verify_client_state *state, const ev_head *head,
                                        const work_verify_timeout_set *event);
void verify_client_state_on_clock_tick(verify_client_state *state, const ev_head *head, const clock_tick *event);
void verify_client_state_on_want(verify_client_state *state, const ev_head *head, const outcall_want *event);
void verify_client_state_on_go(verify_client_state *state, const ev_head *head, const outcall_go *event);
void verify_client_state_on_answered(verify_client_state *state, const ev_head *head,
                                     const outcall_answered_blobs *event);
void verify_client_state_on_done(verify_client_state *state, const ev_head *head, const outcall_done *event);
void verify_client_state_on_started(verify_client_state *state, const ev_head *head, const ev_started *event);
void verify_client_state_on_screen_checks(verify_client_state *state, const ev_head *head,
                                          const work_screen_checks_loaded *event, ev_bytes tail);
void verify_client_state_on_run_started(verify_client_state *state, const ev_head *head,
                                        const work_run_started *event);
void verify_client_state_on_framecheck_done(verify_client_state *state, const ev_head *head,
                                            const framecheck_done *event);
void verify_client_state_on_screen_frame(verify_client_state *state, const ev_head *head,
                                         const work_guest_screen_frame *event);
void verify_client_state_on_playbook(verify_client_state *state, const ev_head *head,
                                     const work_playbook_loaded *event, ev_bytes tail);
void verify_client_state_on_landmark_wanted(verify_client_state *state, const ev_head *head,
                                            const work_guest_landmark_wanted *event);
void verify_client_state_on_verify_replied(verify_client_state *state, const ev_head *head,
                                           const work_verify_replied *event);
void verify_client_state_on_console_lock_closed(verify_client_state *state, const ev_head *head,
                                                const work_guest_console_locked *event);
void verify_client_state_on_unlock_cleared(verify_client_state *state, const ev_head *head,
                                           const guest_console_unlocked *event);
void verify_client_state_on_refusal_cleared(verify_client_state *state, const ev_head *head,
                                            const work_guest_screen_refused *event);
void verify_client_state_on_work_tick(verify_client_state *state, const ev_head *head,
                                      const work_tick *event);
void verify_client_landmark_request_clear(verify_client_state *state);
void verify_client_landmark_clock_tick(verify_client_state *state, const clock_tick *event);
void verify_client_landmark_screen_frame(verify_client_state *state, const work_guest_screen_frame *event);

#endif
