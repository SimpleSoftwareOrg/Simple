#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_GLUE_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_SRC_VIBER_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/viber/viber_types.h"

const viber_config *viber_read_config(const ev_view *view);
const viber_draft *viber_read_draft(const ev_view *view);

unsigned char *viber_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool viber_emit_result(ev_out *out, const outcall_result *event);

void viber_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void viber_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);

#endif
