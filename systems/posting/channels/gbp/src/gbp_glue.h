#ifndef SYSTEMS_POSTING_CHANNELS_GBP_SRC_GBP_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_GBP_SRC_GBP_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_sends/chan_sends.h"
#include "systems/posting/channels/gbp/gbp.h"
#include "systems/posting/shared/posting_content/posting_content.h"

void gbp_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void gbp_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);

void gbp_calls_on_outcall_go(void *state, const ev_head *head, const outcall_go *event);
void gbp_calls_on_outcall_result(void *state, const ev_head *head, const outcall_result *event);
void gbp_calls_on_outcall_done(void *state, const ev_head *head, const outcall_done *event);
void gbp_calls_on_rt_started(void *state, const ev_head *head, const ev_started *event);

__attribute__((warn_unused_result)) const gbp_parse_book *gbp_find_call(const gbp_parse_state *state, uint64_t go_seq);
__attribute__((warn_unused_result)) const posting_content_state *gbp_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const gbp_parse_state *gbp_read_calls(const ev_view *view);
__attribute__((warn_unused_result)) const chan_sends_state *gbp_read_sends(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *gbp_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool gbp_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *gbp_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *gbp_emit_address(ev_out *out, const channels_address *event, uint32_t tail_bytes);

#endif
