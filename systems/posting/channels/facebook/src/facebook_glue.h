#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_SRC_FACEBOOK_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_SRC_FACEBOOK_GLUE_H

#include "systems/posting/channels/chan_sends/chan_sends.h"
#include "systems/posting/channels/facebook/facebook.h"

__attribute__((warn_unused_result)) const posting_content_state *facebook_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const facebook_book *facebook_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const chan_sends_state *facebook_read_sends(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *facebook_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool facebook_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *facebook_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes);

void facebook_book_on_outcall_go(facebook_book *book, const ev_head *head, const outcall_go *event);
void facebook_book_on_outcall_answered(facebook_book *book, const ev_head *head, const outcall_answered *event);
void facebook_book_on_outcall_done(facebook_book *book, const ev_head *head, const outcall_done *event);
void facebook_book_on_started(facebook_book *book, const ev_head *head, const ev_started *event);

void facebook_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void facebook_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);

#endif
