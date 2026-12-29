#ifndef SYSTEMS_MONEY_MONEY_SALES_SRC_SALES_GLUE_H
#define SYSTEMS_MONEY_MONEY_SALES_SRC_SALES_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/money/sales/sales.h"

__attribute__((warn_unused_result)) const money_sales_shared_sales *sales_read_sales_shared(const ev_view *view);

__attribute__((warn_unused_result)) bool sales_emit_receipt_set(ev_out *out, const money_sales_receipt *event);
__attribute__((warn_unused_result)) bool sales_emit_night_totals_dropped(ev_out *out, const money_sales_night_totals *event);
__attribute__((warn_unused_result)) bool sales_emit_taken_up_to(ev_out *out, const money_sales_mark *event);
__attribute__((warn_unused_result)) bool sales_emit_night_totals_set(ev_out *out, const money_sales_night_totals *event);
__attribute__((warn_unused_result)) bool sales_emit_night_visitors_set(ev_out *out, const money_sales_night_visitors *event);
__attribute__((warn_unused_result)) unsigned char *sales_emit_answered_income(ev_out *out, const money_answered_income *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *sales_emit_rejected(ev_out *out, const money_sales_rejected *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *sales_emit_night_figures(ev_out *out, const money_sales_night_figures *event, uint32_t tail_bytes);

void sales_on_put_receipt(const ev_view *view, const ev_head *head, const money_sales_receipt *event, ev_out *out);
void sales_on_put_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out);
void sales_on_put_night_income(const ev_view *view, const ev_head *head, const money_sales_night_income *event, ev_out *out);

#endif
