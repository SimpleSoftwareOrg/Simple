#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_PICTURE_SRC_CHAN_PICTURE_INTERNAL_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_PICTURE_SRC_CHAN_PICTURE_INTERNAL_H

#include <stdbool.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/channels/chan_picture/chan_picture.h"

__attribute__((warn_unused_result)) const chan_picture_state *chan_picture_read_state(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *chan_picture_read_content(const ev_view *view);
__attribute__((warn_unused_result)) chan_picture_scratch *chan_picture_room(ev_out *out);

__attribute__((warn_unused_result)) bool chan_picture_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) bool chan_picture_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) bool chan_picture_emit_said(ev_out *out, const channels_picture_said *event);
__attribute__((warn_unused_result)) unsigned char *chan_picture_emit_request(ev_out *out, const outcall_request_headers *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) uint32_t chan_picture_find_call(const chan_picture_state *state, uint32_t call);
__attribute__((warn_unused_result)) bool chan_picture_has_waiting(const chan_picture_state *state, uint32_t but);
__attribute__((warn_unused_result)) core_str_t chan_picture_address(chan_picture_scratch *room, const posting_content_state *content,
                                                                    const chan_picture_row *row, uint8_t *count);

void chan_picture_on_wanted(const ev_view *view, const ev_head *head, const channels_picture_wanted *event, ev_out *out);
void chan_picture_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void chan_picture_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void chan_picture_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void chan_picture_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);

void chan_picture_state_on_wanted(chan_picture_state *state, const ev_head *head, const channels_picture_wanted *event);
void chan_picture_state_on_said(chan_picture_state *state, const ev_head *head, const channels_picture_said *event);
void chan_picture_state_on_want(chan_picture_state *state, const ev_head *head, const outcall_want *event);
void chan_picture_state_on_go(chan_picture_state *state, const ev_head *head, const outcall_go *event);
void chan_picture_state_on_done(chan_picture_state *state, const ev_head *head, const outcall_done *event);
void chan_picture_state_on_tick(chan_picture_state *state, const ev_head *head, const clock_tick *event);
void chan_picture_state_on_wake(chan_picture_state *state, const ev_head *head, const clock_wake *event);

#endif
