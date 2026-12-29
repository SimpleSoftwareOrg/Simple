#ifndef SYSTEMS_POSTING_CHANNELS_INSTAGRAM_SRC_INSTAGRAM_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_INSTAGRAM_SRC_INSTAGRAM_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_sends/chan_sends.h"
#include "systems/posting/channels/instagram/src/instagram_part.h"

__attribute__((warn_unused_result)) const posting_content_state *instagram_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const instagram_calls *instagram_read_calls(const ev_view *view);
__attribute__((warn_unused_result)) const chan_sends_state *instagram_read_sends(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *instagram_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool instagram_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *instagram_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *instagram_emit_address(ev_out *out, const channels_address *event, uint32_t tail_bytes);

void instagram_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void instagram_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);

void instagram_calls_on_go(void *state, const ev_head *head, const outcall_go *event);
void instagram_calls_on_result(void *state, const ev_head *head, const outcall_result *event);
void instagram_calls_on_started(void *state, const ev_head *head, const ev_started *event);
void instagram_calls_on_carousel_item_ready(void *state, const ev_head *head,
                                            const channels_carousel_item_ready *event, ev_bytes tail);

#endif
