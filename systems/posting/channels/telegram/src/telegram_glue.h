#ifndef SYSTEMS_POSTING_CHANNELS_TELEGRAM_SRC_TELEGRAM_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_TELEGRAM_SRC_TELEGRAM_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/telegram/telegram.h"

__attribute__((warn_unused_result)) const posting_content_state *telegram_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const telegram_go_table *telegram_read_gos(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *telegram_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool telegram_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *telegram_emit_refusal(ev_out *out, const channels_refusal_text *event, uint32_t tail_bytes);

void telegram_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void telegram_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);

#endif
