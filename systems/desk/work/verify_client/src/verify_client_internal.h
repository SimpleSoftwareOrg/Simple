#ifndef SYSTEMS_DESK_WORK_VERIFY_CLIENT_SRC_VERIFY_CLIENT_INTERNAL_H
#define SYSTEMS_DESK_WORK_VERIFY_CLIENT_SRC_VERIFY_CLIENT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/verify_client/verify_client.h"

typedef struct verify_client_build_room {
    verify_client_build_output built;
    unsigned char question[VERIFY_CLIENT_QUESTION_MAX];
    unsigned char scratch[VERIFY_CLIENT_BUILD_SCRATCH];
    unsigned char tail[VERIFY_CLIENT_TAIL_MAX];
} verify_client_build_room;

_Static_assert(sizeof(verify_client_build_room) <= VERIFY_CLIENT_SCRATCH_BYTES, "build room fits the scratch budget");

const verify_client_state *verify_client_read_state(const ev_view *view);
uint32_t verify_client_timeout_limit(const verify_client_state *state);
bool verify_client_tick_expires(const verify_client_state *state, const verify_client_item *item,
                                const clock_tick *event);
bool verify_client_asked_ok(const work_verify_asked *event);
bool verify_client_preview_ok(const work_preview_asked *event);
uint16_t verify_client_slot_free(const verify_client_state *state);
uint16_t verify_client_slot_unassigned(const verify_client_state *state);
uint16_t verify_client_slot_call(const verify_client_state *state, uint32_t call);
uint16_t verify_client_slot_go(const verify_client_state *state, uint64_t go_seq);

bool verify_client_emit_want(ev_out *out, const outcall_want *event);
bool verify_client_emit_result(ev_out *out, const outcall_result *event);
unsigned char *verify_client_emit_request_blobs(ev_out *out, const outcall_request_blobs *event,
                                                uint32_t tail_bytes);
bool verify_client_emit_replied(ev_out *out, const work_verify_replied *event);
bool verify_client_emit_usage(ev_out *out, const work_verify_usage *event);

void verify_client_on_ask(const ev_view *view, const ev_head *head, const work_verify_asked *event, ev_out *out);
void verify_client_on_preview_ask(const ev_view *view, const ev_head *head,
                                  const work_preview_asked *event, ev_out *out);
void verify_client_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void verify_client_on_answered(const ev_view *view, const ev_head *head,
                               const outcall_answered_blobs *event, ev_out *out);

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

#endif
