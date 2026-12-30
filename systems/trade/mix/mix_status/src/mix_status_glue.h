#ifndef SYSTEMS_TRADE_MIX_MIX_STATUS_SRC_MIX_STATUS_GLUE_H
#define SYSTEMS_TRADE_MIX_MIX_STATUS_SRC_MIX_STATUS_GLUE_H

#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_status/mix_status.h"

void mix_status_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
__attribute__((warn_unused_result)) const mix_sales_book *mix_status_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const mix_backfill_book *mix_status_read_backfill(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *mix_status_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
