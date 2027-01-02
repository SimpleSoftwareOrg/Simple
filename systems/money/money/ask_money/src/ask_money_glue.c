#include <stddef.h>
#include <string.h>

#include "systems/money/money/ask_money/src/ask_money_glue.h"
#include "systems/money/money/costs_ask_shared/costs_ask_shared.h"

static void ask_money_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_money_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_money_call_asked_emits[] = {
    {.kind = MONEY_COSTS_LINE_ADDED, .most = 1, .entry = &money_costs_line_added_entry},
    {.kind = MONEY_COSTS_LINE_RENAMED, .most = 1, .entry = &money_costs_line_renamed_entry},
    {.kind = MONEY_COSTS_POSITION_SET, .most = 1, .entry = &money_costs_position_set_entry},
    {.kind = MONEY_COSTS_RATE_SET, .most = 1, .entry = &money_costs_rate_set_entry},
    {.kind = MONEY_COSTS_USUAL_SET, .most = COSTS_LINES_CAP, .entry = &money_costs_usual_set_entry},
    {.kind = MONEY_COSTS_INCOME_VAT_SET, .most = 1, .entry = &money_costs_income_vat_set_entry},
    {.kind = MONEY_COSTS_PERSON_SET, .most = 1, .entry = &money_costs_person_set_entry},
    {.kind = MONEY_COSTS_ENTRY_SET, .most = COSTS_ASK_FILL_MAX, .entry = &money_costs_entry_set_entry},
    {.kind = MONEY_COSTS_DAY_SET, .most = 1, .entry = &money_costs_day_set_entry},
    {.kind = MONEY_FORECAST_PUT, .most = 1, .entry = &money_forecast_put_entry},
    {.kind = MONEY_SALES_PUT_NIGHT_INCOME, .most = 1, .entry = &money_sales_put_night_income_entry},
    {.kind = MONEY_ANSWERED_MONEY, .most = 1, .entry = &money_answered_money_entry},
};

static const ev_handler ask_money_handlers[] = {
    {.kind = MONEY_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_money_thunk_call_asked, .emits = ask_money_call_asked_emits,
     .emit_count = sizeof ask_money_call_asked_emits / sizeof ask_money_call_asked_emits[0]},
};

static const ev_read ask_money_reads[] = {
    {.selector = "money.venue", .bytes = sizeof(money_venue_venue)},
    {.selector = "money.costs", .bytes = sizeof(costs_book)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
};

const ev_module ask_money_module = {
    .name = "money.ask_money",
    .handlers = ask_money_handlers,
    .handler_count = sizeof ask_money_handlers / sizeof ask_money_handlers[0],
    .reads = ask_money_reads,
    .read_count = sizeof ask_money_reads / sizeof ask_money_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_money_scratch),
};

unsigned char *ask_money_emit_money_answered_money(ev_out *out, const money_answered_money *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_ANSWERED_MONEY, MONEY_ANSWERED_MONEY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_money_forecast_put(ev_out *out, const money_forecast_put *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_FORECAST_PUT, MONEY_FORECAST_PUT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_money_sales_put_night_income(ev_out *out, const money_sales_night_income *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_SALES_PUT_NIGHT_INCOME, MONEY_NIGHT_INCOME_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_line_added(ev_out *out, const money_costs_line_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_LINE_ADDED, MONEY_COSTS_LINE_ADDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_line_renamed(ev_out *out, const money_costs_line_renamed *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_LINE_RENAMED, MONEY_COSTS_LINE_RENAMED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_position_set(ev_out *out, const money_costs_position_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_POSITION_SET, MONEY_COSTS_POSITION_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_rate_set(ev_out *out, const money_costs_rate_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_RATE_SET, MONEY_COSTS_RATE_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_usual_set(ev_out *out, const money_costs_usual_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_USUAL_SET, MONEY_COSTS_USUAL_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_income_vat_set(ev_out *out, const money_costs_income_vat_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_INCOME_VAT_SET, MONEY_COSTS_INCOME_VAT_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_person_set(ev_out *out, const money_costs_person_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_PERSON_SET, MONEY_COSTS_PERSON_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_entry_set(ev_out *out, const money_costs_entry_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_ENTRY_SET, MONEY_COSTS_ENTRY_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_money_emit_costs_day_set(ev_out *out, const money_costs_day_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_COSTS_DAY_SET, MONEY_COSTS_DAY_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_venue_venue *ask_money_read_venue(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_venue_venue));
}

const costs_book *ask_money_read_costs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(costs_book));
}

const money_sales_shared_sales *ask_money_read_sales(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(money_sales_shared_sales));
}
