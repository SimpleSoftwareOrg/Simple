#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_SRC_ICASH_PARSE_LINES_GLUE_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_SRC_ICASH_PARSE_LINES_GLUE_H

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_parse_lines/icash_parse_lines.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/trade/mix/catalog/mix_catalog.h"

void icash_parse_lines_gos_on_go(icash_parse_lines_gos *state, const ev_head *head, const outcall_go *event);
void icash_parse_lines_gos_on_put(icash_parse_lines_gos *state, const ev_head *head, const mix_put_receipt_lines *event);
void icash_parse_lines_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);

__attribute__((warn_unused_result)) const icash_parse_lines_gos *icash_parse_lines_read_gos(const ev_view *view);
__attribute__((warn_unused_result)) const icash_parse_receipts_tills *icash_parse_lines_read_tills(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *icash_parse_lines_emit_mix_put_receipt_lines(ev_out *out, const mix_put_receipt_lines *event,
                                                                                                uint32_t tail_bytes);

#endif
