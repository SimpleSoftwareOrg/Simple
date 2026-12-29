#ifndef SYSTEMS_DESK_WORK_CONTENT_BIND_SRC_CBIND_INTERNAL_H
#define SYSTEMS_DESK_WORK_CONTENT_BIND_SRC_CBIND_INTERNAL_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/content_bind/content_bind.h"

enum {
    CBIND_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CBIND_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CBIND_SLOT_OUTCALL_WANT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    CBIND_SLOT_OUTCALL_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    CBIND_SLOT_OUTCALL_RESULT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    CBIND_SLOT_OUTCALL_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    CBIND_SLOT_OUTCALL_REQUEST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    CBIND_SLOT_OUTCALL_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    CBIND_SLOT_CONSOLE_UNLOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    CBIND_SLOT_MONITOR_UP = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    CBIND_SLOT_MONITOR_DOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10
};

typedef struct cbind_req_out {
    outcall_request_headers fixed;
    unsigned char *tail;
    uint32_t tail_cap;
    uint32_t tail_bytes;
} cbind_req_out;

__attribute__((warn_unused_result)) uint8_t cbind_u8_of(uint32_t value);
__attribute__((warn_unused_result)) uint16_t cbind_u16_of(uint32_t value);
__attribute__((warn_unused_result)) uint32_t cbind_u32_of(size_t value);
__attribute__((warn_unused_result)) bool cbind_all_zero(const uint8_t *bytes, size_t count);
void cbind_hex_encode(const uint8_t *src, size_t count, char *dst);
__attribute__((warn_unused_result)) bool cbind_config_valid(const work_club_config_set *header, ev_bytes tail);
typedef struct cbind_req_ctx {
    const content_bind_state *state;
    const ev_head *head;
    const outcall_go *event;
    unsigned char *scratch;
} cbind_req_ctx;

__attribute__((warn_unused_result)) uint32_t cbind_build_blob_req(const cbind_req_ctx *ctx, cbind_req_out *built);
__attribute__((warn_unused_result)) bool cbind_job_content_ok(const work_club_job_content *event, ev_bytes tail);
__attribute__((warn_unused_result)) uint8_t cbind_job_precheck(const work_club_job_content *event, const work_club_image_ref *images, uint8_t *out_slot);
__attribute__((warn_unused_result)) bool cbind_expected_blob(const content_bind_state *state, uint8_t slot, uint8_t out_hash[32], uint32_t *out_bytes);
void cbind_fill_image_hashes(const cbind_job *job, uint8_t out_hashes[WORK_CONTENT_IMAGE_HASHES_BYTES]);

__attribute__((warn_unused_result)) const content_bind_state *content_bind_read_state(const ev_view *view);
__attribute__((warn_unused_result)) bool content_bind_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) unsigned char *content_bind_emit_request(ev_out *out, const outcall_request_headers *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool content_bind_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) bool content_bind_emit_fail_detail(ev_out *out, const work_club_fail_detail *event);
__attribute__((warn_unused_result)) bool content_bind_emit_content_failed(ev_out *out, const work_content_failed *event);
__attribute__((warn_unused_result)) unsigned char *content_bind_emit_content_bound(ev_out *out, const work_content_bound *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *content_bind_emit_media_stage(ev_out *out, const work_media_stage_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool content_bind_emit_run_wanted(ev_out *out, const work_run_wanted *event);

void content_bind_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void content_bind_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void content_bind_on_job_content(const ev_view *view, const ev_head *head, const work_club_job_content *event, ev_out *out);
void content_bind_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void content_bind_on_answered(const ev_view *view, const ev_head *head, const outcall_answered_headers *event, ev_out *out);
void content_bind_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void content_bind_on_media_staged(const ev_view *view, const ev_head *head, const work_media_staged *event, ev_out *out);
void content_bind_on_unlocked(const ev_view *view, const ev_head *head, const guest_console_unlocked *event, ev_out *out);
void content_bind_on_monitor_up(const ev_view *view, const ev_head *head, const guest_monitor_up *event, ev_out *out);

void content_bind_state_on_config_set(content_bind_state *state, const ev_head *head, const work_club_config_set *event, ev_bytes tail);
void content_bind_state_on_locked(content_bind_state *state, const ev_head *head, const work_guest_console_locked *event);
void content_bind_state_on_unlocked(content_bind_state *state, const ev_head *head, const guest_console_unlocked *event);
void content_bind_state_on_monitor_up(content_bind_state *state, const ev_head *head, const guest_monitor_up *event);
void content_bind_state_on_monitor_down(content_bind_state *state, const ev_head *head, const guest_monitor_down *event);
void content_bind_state_on_job_content(content_bind_state *state, const ev_head *head, const work_club_job_content *event, ev_bytes tail);
void content_bind_state_on_answered(content_bind_state *state, const ev_head *head, const outcall_answered_headers *event);
void content_bind_state_on_answered_old(content_bind_state *state, const ev_head *head, const outcall_answered *event);
void content_bind_state_on_want(content_bind_state *state, const ev_head *head, const outcall_want *event);
void content_bind_state_on_go(content_bind_state *state, const ev_head *head, const outcall_go *event);
void content_bind_state_on_result(content_bind_state *state, const ev_head *head, const outcall_result *event);
void content_bind_state_on_done(content_bind_state *state, const ev_head *head, const outcall_done *event);
void content_bind_state_on_content_failed(content_bind_state *state, const ev_head *head, const work_content_failed *event);
void content_bind_state_on_stage_want(content_bind_state *state, const ev_head *head, const work_media_stage_wanted *event);
void content_bind_state_on_media_staged(content_bind_state *state, const ev_head *head, const work_media_staged *event);
void content_bind_state_on_run_wanted(content_bind_state *state, const ev_head *head, const work_run_wanted *event);
void content_bind_state_on_wake(content_bind_state *state, const ev_head *head, const clock_wake *event);
void content_bind_state_on_started(content_bind_state *state, const ev_head *head, const ev_started *event);

#endif
