#ifndef SYSTEMS_MONEY_MONEY_FORECAST_SRC_FORECAST_GLUE_H
#define SYSTEMS_MONEY_MONEY_FORECAST_SRC_FORECAST_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/money/forecast/forecast.h"

enum { FORECAST_VALID = 0, FORECAST_US_PER_SECOND = 1000000 };

typedef struct forecast_result {
    uint8_t outcome;
    uint8_t reason;
    int32_t night;
    const forecast_record *replaced;
} forecast_result;

__attribute__((warn_unused_result)) const forecast_nights *forecast_read_nights(const ev_view *view);

__attribute__((warn_unused_result)) bool forecast_emit_money_forecast_set(ev_out *out, const money_forecast_set *event);
__attribute__((warn_unused_result)) bool forecast_emit_money_forecast_rejected(ev_out *out, const money_forecast_rejected *event);
__attribute__((warn_unused_result)) bool forecast_emit_money_answered_money(ev_out *out, const money_answered_money *event);

__attribute__((warn_unused_result)) bool forecast_emit_set(ev_out *out, const forecast_record *record);
__attribute__((warn_unused_result)) bool forecast_emit_rejected(ev_out *out, int32_t night, uint8_t reason);
__attribute__((warn_unused_result)) bool forecast_emit_answered(ev_out *out, const call_request *call, const forecast_result *result);

void forecast_on_put(const ev_view *view, const ev_head *head, const money_forecast_put *event, ev_out *out);
void forecast_nights_on_set(forecast_nights *nights, const ev_head *head, const money_forecast_set *event);
void forecast_nights_on_cleared(forecast_nights *nights, const ev_head *head, const money_forecast_cleared *event);
void forecast_nights_on_rejected(forecast_nights *nights, const ev_head *head, const money_forecast_rejected *event);

__attribute__((warn_unused_result)) int64_t forecast_seconds(const ev_head *head);
__attribute__((warn_unused_result)) bool forecast_call_holds(const call_request *call);
__attribute__((warn_unused_result)) uint8_t forecast_put_problem(const money_forecast_put *put, int64_t made_utc);
__attribute__((warn_unused_result)) uint8_t forecast_stored_problem(const forecast_nights *nights, const forecast_record *stored, int64_t made_utc);
__attribute__((warn_unused_result)) forecast_record forecast_candidate(const money_forecast_put *put, int64_t made_utc);
__attribute__((warn_unused_result)) bool forecast_same_figures(const forecast_record *stored, const forecast_record *candidate);
__attribute__((warn_unused_result)) uint32_t forecast_lower_bound(const forecast_nights *nights, int32_t night);

#endif
