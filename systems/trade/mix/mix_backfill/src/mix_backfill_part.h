#ifndef SYSTEMS_TRADE_MIX_MIX_BACKFILL_SRC_MIX_BACKFILL_PART_H
#define SYSTEMS_TRADE_MIX_MIX_BACKFILL_SRC_MIX_BACKFILL_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"

enum { MIX_BACKFILL_SHAPE_LINE = 1, MIX_BACKFILL_KEY_DAY = 1, MIX_BACKFILL_KEY_COUNT = 2, MIX_BACKFILL_KEY_TEXT = 3 };

void mix_backfill_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void mix_backfill_book_on_wanted(mix_backfill_book *book, const ev_head *head, const mix_backfill_wanted *event);

__attribute__((warn_unused_result)) bool mix_backfill_parse(args_reader *reader, int32_t tonight, mix_backfill_wanted *wanted);

__attribute__((warn_unused_result)) unsigned char *mix_backfill_emit_backfill_wanted(ev_out *out, const mix_backfill_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *mix_backfill_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
