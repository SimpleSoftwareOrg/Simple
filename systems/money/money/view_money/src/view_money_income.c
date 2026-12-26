#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/src/view_money_glue.h"

static void put_visitors(rows *builder, uint32_t visitors) {
    if (visitors == 0) return;
    rows_literal(builder, ", visitors ");
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, visitors);
}

static void put_replaced(rows *builder, const money_answered_income *answered) {
    if (answered->before_source != MONEY_SOURCE_TOTALS) {
        rows_literal(builder, "Set.\n");
        return;
    }
    rows_literal(builder, "Set; before it was bar ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, answered->before_bar_cents);
    rows_literal(builder, ", door ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, answered->before_door_cents);
    put_visitors(builder, answered->before_visitors);
    rows_literal(builder, ".\n");
}

static void put_not_over(rows *builder, int32_t night) {
    rows_literal(builder, "Refused: the night of ");
    words_put_date(builder, VIEW_MONEY_KEY_DATE, night);
    rows_literal(builder, " is not over; it ends ");
    view_money_put_local_time(builder, eutime_night_start_utc(night + 1, MONEY_VENUE_UTC_OFFSET_S));
    rows_literal(builder, "; nothing changed.\n");
}

static void put_refused(rows *builder, const money_answered_income *answered) {
    if (answered->reason == MONEY_SALES_REJECT_BAD_TIME) {
        put_not_over(builder, answered->night);
    } else if (answered->reason == MONEY_SALES_REJECT_HAS_RECEIPTS) {
        rows_literal(builder, "Refused: the night of ");
        words_put_date(builder, VIEW_MONEY_KEY_DATE, answered->night);
        rows_literal(builder, " has POS receipts, and receipts always count; nothing changed.\n");
    } else if (answered->reason == MONEY_SALES_REJECT_FULL) {
        rows_literal(builder, "Refused: the income table is full (");
        rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, MONEY_SALES_SHARED_NIGHTS_CAP);
        rows_literal(builder, " nights); nothing changed.\n");
    } else {
        rows_literal(builder, "Refused: the income is not valid (reason ");
        rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, answered->reason);
        rows_literal(builder, "); nothing changed.\n");
    }
}

static void put_stored(rows *builder, const view_money_income_subject *subject) {
    int32_t night = subject->answered->night;
    const money_sales_shared_night *now = money_sales_shared_night_of(subject->sales, night);
    rows_literal(builder, "Income of night ");
    words_put_date(builder, VIEW_MONEY_KEY_DATE, night);
    rows_literal(builder, " (");
    view_money_put_weekday(builder, night, true);
    if (now == NULL || now->source != MONEY_SOURCE_TOTALS) {
        rows_literal(builder, "): none set by hand.\n");
        return;
    }
    rows_literal(builder, "): ");
    words_put_euro(builder, VIEW_MONEY_KEY_AMOUNT, view_money_add(now->bar_cents, now->door_cents));
    rows_literal(builder, " = bar ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, now->bar_cents);
    rows_literal(builder, ", door ");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, now->door_cents);
    put_visitors(builder, now->visitors);
    rows_literal(builder, ", gross (VAT included).\n");
}

static void fill_income(rows *builder, const void *subject) {
    const view_money_income_subject *view_subject = subject;
    uint8_t outcome = view_subject->answered->outcome;
    rows_begin(builder, VIEW_MONEY_SHAPE_HEAD);
    if (outcome == MONEY_OUTCOME_REFUSED) {
        put_refused(builder, view_subject->answered);
        return;
    }
    if (outcome == MONEY_OUTCOME_CHANGED) put_replaced(builder, view_subject->answered);
    if (outcome == MONEY_OUTCOME_UNCHANGED) rows_literal(builder, "Unchanged.\n");
    put_stored(builder, view_subject);
}

static bool answer_holds(const view_money_income_subject *subject) {
    const money_answered_income *event = subject->answered;
    if (subject->sales == NULL || event->call.ticket.tool != MONEY_TOOL_SET_NIGHT_INCOME) return false;
    if (event->night < MONEY_NIGHT_MIN || event->night > MONEY_NIGHT_MAX) return false;
    return event->outcome == MONEY_OUTCOME_CHANGED || event->outcome == MONEY_OUTCOME_UNCHANGED ||
           event->outcome == MONEY_OUTCOME_REFUSED;
}

void view_money_on_answered_income(const ev_view *view, const ev_head *head, const money_answered_income *event,
                                   ev_out *out) {
    view_money_income_subject subject = {.answered = event, .sales = view_money_read_sales(view)};
    rows_reply reply = {.fill = fill_income, .subject = &subject, .is_error = event->outcome == MONEY_OUTCOME_REFUSED};
    (void)head;
    if (!answer_holds(&subject)) reply = (rows_reply){.fill = view_money_fill_broken, .is_error = 1};
    view_money_send(out, &reply, event->call.ticket.conn);
}
