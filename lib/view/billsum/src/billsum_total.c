#include <stddef.h>

#include "lib/view/billsum/billsum.h"

enum { WHOLE_PERCENT = 100, HALF_PERCENT = 50 };

static billsum_answer check_line(const billsum_line *line) {
    if (line->pieces == 0 || line->pieces > BILLSUM_PIECES) return BILLSUM_BAD_PIECES;
    if (line->reason >= BILLSUM_REASONS) return BILLSUM_BAD_REASON;
    if (line->reason != BILLSUM_SOLD) {
        return line->price_cents == 0 && line->percent_off == 0 ? BILLSUM_FINE : BILLSUM_FREE_HAS_PRICE;
    }
    if (line->price_cents <= 0 || line->price_cents > BILLSUM_PRICE_CENTS) return BILLSUM_BAD_PRICE;
    return line->percent_off > BILLSUM_PERCENT ? BILLSUM_BAD_PERCENT : BILLSUM_FINE;
}

billsum_answer billsum_line_cents(const billsum_line *line, int64_t *cents) {
    billsum_answer answer = check_line(line);
    int64_t sum = 0;
    if (answer != BILLSUM_FINE) return answer;
    sum = (int64_t)line->price_cents * line->pieces * (WHOLE_PERCENT - line->percent_off);
    sum = (sum + HALF_PERCENT) / WHOLE_PERCENT;
    if (line->reason == BILLSUM_SOLD && sum == 0) return BILLSUM_ROUNDED_AWAY;
    *cents = sum;
    return BILLSUM_FINE;
}

billsum_answer billsum_add_line(billsum_total *total, const billsum_line *line) {
    int64_t cents = 0;
    int64_t listed = 0;
    billsum_answer answer = billsum_line_cents(line, &cents);
    if (answer != BILLSUM_FINE) return answer;
    if (total->lines >= BILLSUM_LINES) return BILLSUM_TOO_MANY_LINES;
    if (cents > BILLSUM_TURNOVER_CENTS - total->turnover_cents) return BILLSUM_TOO_MUCH;
    listed = (int64_t)line->price_cents * line->pieces;
    total->listed_cents += listed;
    total->discount_cents += listed - cents;
    total->turnover_cents += cents;
    total->due_cents = total->turnover_cents + total->tip_cents;
    total->pieces[line->reason] += line->pieces;
    total->lines++;
    return BILLSUM_FINE;
}

billsum_answer billsum_set_tip(billsum_total *total, int64_t tip_cents) {
    if (tip_cents < 0 || tip_cents > BILLSUM_TIP_CENTS) return BILLSUM_BAD_TIP;
    total->tip_cents = tip_cents;
    total->due_cents = total->turnover_cents + tip_cents;
    return BILLSUM_FINE;
}
