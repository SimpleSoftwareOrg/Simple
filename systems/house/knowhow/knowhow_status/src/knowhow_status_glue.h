#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STATUS_SRC_KNOWHOW_STATUS_GLUE_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STATUS_SRC_KNOWHOW_STATUS_GLUE_H

#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_status/knowhow_status.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"

void knowhow_status_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
__attribute__((warn_unused_result)) const knowhow_tally_saw *knowhow_status_read_tally(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *knowhow_status_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
