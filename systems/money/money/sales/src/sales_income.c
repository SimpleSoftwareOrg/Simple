#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/sales/src/sales_glue.h"
#include "systems/money/money/sales/src/sales_night.h"

enum { MICROS_PER_SECOND = 1000000 };

typedef struct sales_income_step {
    const money_sales_shared_sales *part;
    const money_sales_shared_night *record;
    const money_sales_night_income *income;
} sales_income_step;

static bool call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool night_is_over(const ev_head *head, int32_t night) {
    if (!ev_time_known(head)) return false;
    return head->time_us / MICROS_PER_SECOND >= eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

static uint8_t refusal_of(const sales_income_step *step, const ev_head *head) {
    uint8_t problem = sales_income_problem(step->income);
    if (problem != SALES_VALID) return problem;
    if (!night_is_over(head, step->income->night)) return SALES_REJECT_BAD_TIME;
    if (step->record == NULL) return money_sales_shared_nights_full(step->part) ? MONEY_SALES_REJECT_FULL : SALES_VALID;
    return step->record->source == MONEY_SOURCE_RECEIPTS ? SALES_REJECT_HAS_RECEIPTS : SALES_VALID;
}

static void answer(ev_out *out, const sales_income_step *step, uint8_t outcome, uint8_t reason) {
    money_answered_income answered;
    memset(&answered, 0, sizeof answered);
    answered.call = step->income->call;
    answered.night = step->income->night;
    answered.outcome = outcome;
    answered.reason = reason;
    if (step->record != NULL && step->record->source <= MONEY_SOURCE_TOTALS) {
        answered.before_bar_cents = step->record->bar_cents;
        answered.before_door_cents = step->record->door_cents;
        answered.before_visitors = step->record->visitors;
        answered.before_source = step->record->source;
    }
    if (sales_emit_answered_income(out, &answered, 0) != NULL) ev_commit(out);
}

static void refuse(ev_out *out, const sales_income_step *step, uint8_t reason) {
    money_sales_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.night = step->income->night;
    rejected.command = MONEY_SALES_COMMAND_NIGHT_TOTALS;
    rejected.reason = reason;
    if (sales_emit_rejected(out, &rejected, 0) == NULL) return;
    ev_commit(out);
    answer(out, step, MONEY_OUTCOME_REFUSED, reason);
}

static bool totals_differ(const sales_income_step *step) {
    const money_sales_shared_night *record = step->record;
    if (record == NULL || record->source != MONEY_SOURCE_TOTALS) return true;
    return record->bar_cents != step->income->bar_cents || record->door_cents != step->income->door_cents;
}

static bool visitors_differ(const sales_income_step *step) {
    if (step->income->visitors == 0) return false;
    return step->record == NULL || step->record->visitors != step->income->visitors;
}

static bool set_totals(ev_out *out, const money_sales_night_income *income) {
    money_sales_night_totals totals;
    memset(&totals, 0, sizeof totals);
    totals.night = income->night;
    totals.bar_cents = income->bar_cents;
    totals.door_cents = income->door_cents;
    return sales_emit_night_totals_set(out, &totals);
}

static void publish_night(const sales_income_step *step, ev_out *out) {
    sales_change change;
    if (!sales_change_open(&change, step->part, step->income->night, money_sales_shared_taken_up_to(step->part))) return;
    sales_change_totals(&change);
    if (sales_change_differs(&change)) sales_change_publish(&change, out);
}

static void store(ev_out *out, const sales_income_step *step) {
    const money_sales_night_income *income = step->income;
    money_sales_night_visitors visitors = {.night = income->night, .visitors = income->visitors};
    if (totals_differ(step) && !set_totals(out, income)) return;
    if (visitors_differ(step) && !sales_emit_night_visitors_set(out, &visitors)) return;
    publish_night(step, out);
    answer(out, step, MONEY_OUTCOME_CHANGED, 0);
}

void sales_on_put_night_income(const ev_view *view, const ev_head *head, const money_sales_night_income *event, ev_out *out) {
    sales_income_step step = {.part = sales_read_sales_shared(view), .income = event};
    uint8_t reason;
    if (step.part == NULL || !call_holds(&event->call)) return;
    step.record = money_sales_shared_night_of(step.part, event->night);
    reason = refusal_of(&step, head);
    if (reason != SALES_VALID) {
        refuse(out, &step, reason);
    } else if (totals_differ(&step) || visitors_differ(&step)) {
        store(out, &step);
    } else {
        answer(out, &step, MONEY_OUTCOME_UNCHANGED, 0);
    }
}
