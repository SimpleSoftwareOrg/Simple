#ifndef SYSTEMS_POSTING_CHANNELS_NOTICE_SEND_SRC_NOTICE_SEND_INTERNAL_H
#define SYSTEMS_POSTING_CHANNELS_NOTICE_SEND_SRC_NOTICE_SEND_INTERNAL_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/channels/notice_send/notice_send.h"

enum {
    NOTICE_SEND_SLOT_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    NOTICE_SEND_SLOT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1
};

__attribute__((warn_unused_result)) const notice_send_state *notice_send_read_notice_send(const ev_view *view);
__attribute__((warn_unused_result)) bool notice_send_emit_outcall_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) bool notice_send_emit_outcall_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) bool notice_send_emit_notice_ended(ev_out *out, const channels_notice_ended *event);
__attribute__((warn_unused_result)) unsigned char *notice_send_emit_outcall_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);

void notice_send_on_notice_wanted(const ev_view *view, const ev_head *head, const editorial_notice_wanted *event, ev_out *out);
void notice_send_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void notice_send_state_on_clock_tick(notice_send_state *state, const ev_head *head, const clock_tick *event);
void notice_send_state_on_clock_wake(notice_send_state *state, const ev_head *head, const clock_wake *event);
void notice_send_state_on_outcall_want(notice_send_state *state, const ev_head *head, const outcall_want *event);
void notice_send_state_on_notice_ended(notice_send_state *state, const ev_head *head, const channels_notice_ended *event);
void notice_send_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void notice_send_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void notice_send_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void notice_send_state_on_notices_set(notice_send_state *state, const ev_head *head, const editorial_notices_set *event);
void notice_send_state_on_notice_wanted(notice_send_state *state, const ev_head *head, const editorial_notice_wanted *event,
                                        ev_bytes tail);
void notice_send_state_on_outcall_go(notice_send_state *state, const ev_head *head, const outcall_go *event);

#endif
