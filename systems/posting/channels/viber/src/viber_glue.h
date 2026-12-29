#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/viber/viber_types.h"

__attribute__((warn_unused_result)) const posting_content_state *viber_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const viber_go_table *viber_read_gos(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *viber_emit_request(ev_out *out, const outcall_request_headers *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool viber_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *viber_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes);

void viber_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void viber_on_answered(const ev_view *view, const ev_head *head, const outcall_answered_headers *event, ev_out *out);

#endif
