#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_SRC_ASK_MONEY_GLUE_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_SRC_ASK_MONEY_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

typedef struct ask_money_run {
    const call_request *call;
    args_reader *reader;
    const money_venue_venue *venue;
    const costs_book *book;
    const money_sales_shared_sales *sales;
    core_arena_t *arena;
    int64_t time_us;
    ev_out *out;
} ask_money_run;

__attribute__((warn_unused_result)) unsigned char *ask_money_emit_money_answered_money(ev_out *out, const money_answered_money *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_money_forecast_put(ev_out *out, const money_forecast_put *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_money_sales_put_night_income(ev_out *out, const money_sales_night_income *event,
                                                                                                uint32_t tail_bytes);
__attribute__((warn_unused_result)) const money_venue_venue *ask_money_read_venue(const ev_view *view);
__attribute__((warn_unused_result)) const costs_book *ask_money_read_costs(const ev_view *view);
__attribute__((warn_unused_result)) const money_sales_shared_sales *ask_money_read_sales(const ev_view *view);

void ask_money_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_money_get(const ask_money_run *run);
void ask_money_list(const ask_money_run *run);
void ask_money_set(const ask_money_run *run);
void ask_money_income(const ask_money_run *run);
void ask_money_costs(const ask_money_run *run);
void ask_money_answer(const money_answered_money *answered, core_str_t text, ev_out *out);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_line_added(ev_out *out, const money_costs_line_added *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_line_renamed(ev_out *out, const money_costs_line_renamed *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_position_set(ev_out *out, const money_costs_position_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_rate_set(ev_out *out, const money_costs_rate_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_usual_set(ev_out *out, const money_costs_usual_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_person_set(ev_out *out, const money_costs_person_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_entry_set(ev_out *out, const money_costs_entry_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_day_set(ev_out *out, const money_costs_day_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ask_money_emit_costs_income_vat_set(ev_out *out, const money_costs_income_vat_set *event,
                                                                                       uint32_t tail_bytes);

void ask_money_close(const ask_money_run *run, money_answered_money *answered);
void ask_money_refuse(const ask_money_run *run);
__attribute__((warn_unused_result)) bool ask_money_refused(const ask_money_run *run);
__attribute__((warn_unused_result)) bool ask_money_known(const ask_money_run *run, const char *const *names, uint8_t count);

#endif
